// SPDX-License-Identifier: GPL-2.0+
/*
 * Axiado SoCs System MMU driver (Arm SMMUv2, MMU-500)
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Based on the Axiado software SMMU driver (ax_smmu_api.c, sample/): same
 * client table (IP -> SMMU block, StreamID), same programming sequence and
 * register values. Reference: Arm IHI 0062 (SMMU architecture, v1 and v2).
 *
 * Register frame of an instance:
 *   page 0                    global space 0: sCR0, sCR1, IDR, sGFSR, TLBI,
 *                             SMRn (0x800), S2CRn (0xc00)
 *   page 1                    global space 1: CBARn, CBFRSYNRAn, CBA2Rn
 *   cb_offset + n * page      context bank n: SCTLR, TCR, TTBR, MAIR, FSR...
 * cb_offset is half the frame (IDR1.NUMPAGENDXB); a 64 KiB block with 4 KiB
 * pages holds 8 context banks.
 *
 * SMR n, S2CR n and context bank n are used together, as in the software
 * driver. Translation is stage 1 with stage 2 bypass (CBAR type 1), AArch64
 * 4 KiB granule, one table per context bank: the clients of one SMMU see the
 * same input addresses (e.g. host addresses behind PCIe) but need different
 * outputs. The tables live in normal memory that the SMMU walks on its own,
 * so every CPU write to them is flushed.
 */

#include <cpu_func.h>
#include <dm.h>
#include <malloc.h>
#include <stdio.h>
#include <asm/cache.h>
#include <asm/io.h>
#include <linux/bitfield.h>
#include <linux/bitops.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/sizes.h>
#include <linux/string.h>
#include <linux/types.h>

#include "ax_diag.h"
#include "ax_mmu.h"

/* ---- Timing (ms / us) ------------------------------------------------ */
#define SMMU_TLB_SYNC_TIMEOUT_MS    100     /* sTLBGSTATUS.GSACTIVE cleared */
#define SMMU_ATOS_TIMEOUT_MS        100     /* CBn_ATSR.ACTIVE cleared */
#define SMMU_POLL_US                10

/* ---- Global register space 0 (page 0) ---------------------------------- */
#define SMMU_SCR0               0x000
#define SCR0_CLIENTPD           BIT(0)  /* 1: SMMU disabled, all bypass */
#define SCR0_USFCFG             BIT(10) /* 1: unmatched streams fault */
#define SMMU_SCR1               0x004   /* Secure only */
#define SCR1_NS_MASK            0xFFFF0000  /* NSNUMCBO = NSNUMSMRGO = 0 */
#define SMMU_IDR(n)             (0x020 + (n) * 4)
#define IDR0_NUMSMRG            GENMASK(7, 0)
#define IDR0_NUMSIDB            GENMASK(12, 9)
#define IDR0_CTTW               BIT(14)
#define IDR0_ATOSNS             BIT(26) /* 1: no ATOS */
#define IDR0_S2TS               BIT(29)
#define IDR0_S1TS               BIT(30)
#define IDR1_NUMCB              GENMASK(7, 0)
#define IDR1_NUMPAGENDXB        GENMASK(30, 28)
#define IDR1_PAGESIZE           BIT(31) /* 1: 64 KiB pages */
#define IDR2_OAS                GENMASK(7, 4)
#define IDR2_UBS                GENMASK(11, 8)
#define IDR2_PTFS_4K            BIT(12)
#define IDR7_MINOR              GENMASK(3, 0)
#define IDR7_MAJOR              GENMASK(7, 4)
#define SMMU_GFAR               0x040
#define SMMU_GFSR               0x048
#define SMMU_GFSYNR0            0x050
#define SMMU_GFSYNR1            0x054
#define GFSYNR1_SID             GENMASK(15, 0)
#define SMMU_STLBIALL           0x060
#define SMMU_TLBIALLNSNH        0x068
#define SMMU_TLBGSYNC           0x070
#define SMMU_TLBGSTATUS         0x074
#define TLBGSTATUS_GSACTIVE     BIT(0)
#define SMMU_NSGFSR             0x448   /* Non-secure alias of sGFSR */

#define SMMU_SMR(n)             (0x800 + (n) * 4)
#define SMR_VALID               BIT(31)
#define SMR_ID                  GENMASK(14, 0)
/* SMR.MASK bits 14:10 set: SID bits 14:10 are ignored (software driver) */
#define SMR_SID_IGNORE          GENMASK(30, 26)

#define SMMU_S2CR(n)            (0xc00 + (n) * 4)
#define S2CR_CBNDX              GENMASK(7, 0)
#define S2CR_TYPE               GENMASK(17, 16)
#define S2CR_TYPE_TRANS         0
#define S2CR_TYPE_BYPASS        1
#define S2CR_TYPE_FAULT         2
/* Arm recommended: no read/write allocate, non-transient (software driver) */
#define S2CR_PRESET             (BIT(29) | GENMASK(23, 20))

/* ---- Global register space 1 (page 1) ---------------------------------- */
#define SMMU_CBAR(n)            (0x000 + (n) * 4)
#define CBAR_HYPC               BIT(10)
#define CBAR_TYPE               GENMASK(17, 16)
#define CBAR_TYPE_S1_S2BYPASS   1
#define SMMU_CBFRSYNRA(n)       (0x400 + (n) * 4)
#define CBFRSYNRA_SID           GENMASK(15, 0)
#define SMMU_CBA2R(n)           (0x800 + (n) * 4)
#define CBA2R_VA64              BIT(0)

/* ---- Context bank n ----------------------------------------------------- */
#define CB_SCTLR                0x000
#define SCTLR_M                 BIT(0)
#define SCTLR_CFRE              BIT(5)  /* report context faults in FSR */
#define SCTLR_CFIE              BIT(6)
#define SCTLR_HUPCF             BIT(8)
#define CB_TCR2                 0x010
#define TCR2_PASIZE             GENMASK(2, 0)
#define TCR2_SEP                GENMASK(17, 15)
#define TCR2_SEP_UPSTREAM       7       /* sign extension not performed */
#define CB_TTBR0                0x020
#define CB_TTBR1                0x028
#define CB_TCR                  0x030
#define TCR_T0SZ                GENMASK(5, 0)
#define TCR_IRGN0               GENMASK(9, 8)
#define TCR_ORGN0               GENMASK(11, 10)
#define TCR_RGN_WBWA            1
#define TCR_SH0                 GENMASK(13, 12)
#define TCR_SH_ISH              3
#define TCR_TG0                 GENMASK(15, 14)
#define TCR_TG0_4K              0
#define TCR_EPD1                BIT(23) /* no walk through TTBR1 */
#define CB_MAIR0                0x038
#define CB_MAIR1                0x03c
#define CB_PAR                  0x050
#define PAR_F                   BIT_ULL(0)
#define PAR_PA                  GENMASK_ULL(47, 12)
#define CB_FSR                  0x058
#define CB_FAR                  0x060
#define CB_FSYNR0               0x068
#define CB_ATS1PR               0x800
#define CB_ATS1PW               0x808
#define CB_ATSR                 0x8f0
#define ATSR_ACTIVE             BIT(0)

/* MAIR attribute index 0: normal WB RW-allocate, 1: device nGnRE */
#define MAIR_IDX_NORMAL         0
#define MAIR_IDX_DEVICE         1
#define MAIR0_VALUE             0x000004ff

/* ---- Stage 1 translation table (AArch64, 4 KiB granule) ----------------- */
#define PT_ENTRIES              512
#define PT_VALID                BIT_ULL(0)
#define PT_TABLE                BIT_ULL(1)  /* level 1/2: table, level 3: page */
#define PT_ADDR                 GENMASK_ULL(47, 12)
#define PT_ATTRIDX              GENMASK_ULL(4, 2)
#define PT_AP_EL0               BIT_ULL(6)  /* AP[1]: unprivileged access */
#define PT_AP_RO                BIT_ULL(7)  /* AP[2]: read-only */
#define PT_SH                   GENMASK_ULL(9, 8)
#define PT_SH_ISH               3
#define PT_AF                   BIT_ULL(10)
#define PT_PXN                  BIT_ULL(53)
#define PT_UXN                  BIT_ULL(54)
#define PT_L1_SHIFT             30
#define PT_L2_SHIFT             21
#define PT_L3_SHIFT             12

/* ---- Driver limits ----------------------------------------------------- */
#define SMMU_VA_BITS_MAX        39      /* one level 1 table */
#define SMMU_VA_BITS_MIN        31      /* lowest size level 1 can start at */
#define SMMU_PT_MAX_TABLES      64      /* level 2 and level 3 tables */
#define SMMU_MAX_CB             8       /* AX_MAX_NUM_CONTEXT_BANK */

struct smmu_dev {
    const char *name;
    phys_addr_t base;
    ulong size;                 /* register region size, 0 = not known */

    /* from the ID registers, see smmu_read_geom() */
    u8 pg_shift;
    ulong cb_off;
    u8 num_cb;                  /* usable: min(NUMCB, NUMSMRG, 8) */
    u8 sid_bits;

    bool initialized;
    u8 va_bits;
    u8 oas_enc;                 /* IDR2.OAS, also TCR2.PASIZE */
    bool cttw;
    bool s1;                    /* stage 1 with the 4 KiB granule */
    u64 *pgd[SMMU_MAX_CB];      /* level 1 table of each context bank */
    struct {
        u64 *tbl;
        u8 cb;
    } pt[SMMU_PT_MAX_TABLES];   /* level 2 and 3 tables, by owner */
    uint pt_num;
};

#define SMMU_DEV(_name, _base, _end) \
    { .name = _name, .base = _base, .size = (_end) - (_base) + 1 }

/*
 * The DISP block also serves the GPU, SP serves eMMC and SDIO, and ML<n>
 * serves the ML<n> M55 and NPUs (see smmu_clients[]). "user" has no base
 * until ax_mmu_set_base() gives it one.
 */
static struct smmu_dev smmu_devs[] = {
    SMMU_DEV("dma", AX3000_CSR_BASE_ADRS_SMMU, AX3000_CSR_END_ADRS_SMMU),
    SMMU_DEV("sp", AX3000_CSR_BASE_SP_SMMU, AX3000_CSR_BASE_SP_SMMU + 0xffff),
    SMMU_DEV("disp", AX3000_CSR_BASE_DISP_SMMU, AX3000_CSR_END_DISP_SMMU),
    SMMU_DEV("usb", AX3000_CSR_BASE_USB_SMMU, AX3000_CSR_END_USB_SMMU),
    SMMU_DEV("hcp", AX3000_CSR_BASE_HCP_SMMU, AX3000_CSR_END_HCP_SMMU),
    /* SMMU_DEV("fwl", AX3000_CSR_BASE_FWL_SMMU, AX3000_CSR_END_FWL_SMMU), */
    /* SMMU_DEV("pcie_x2", AX3000_CSR_BASE_PCIE_X2_SMMU, */
    /*          AX3000_CSR_END_PCIE_X2_SMMU), */
    /* SMMU_DEV("pcie_x1", AX3000_CSR_BASE_PCIE_X1_SMMU, */
    /*          AX3000_CSR_END_PCIE_X1_SMMU), */
    /* SMMU_DEV("ml0", AX3000_CSR_BASE_ML0_SMMU, AX3000_CSR_END_ML0_SMMU), */
    /* SMMU_DEV("ml1", AX3000_CSR_BASE_ML1_SMMU, AX3000_CSR_END_ML1_SMMU), */
    /* SMMU_DEV("ml2", AX3000_CSR_BASE_ML2_SMMU, AX3000_CSR_END_ML2_SMMU), */
    /* SMMU_DEV("ml3", AX3000_CSR_BASE_ML3_SMMU, AX3000_CSR_END_ML3_SMMU), */
    /* SMMU_DEV("r52", AX3000_CSR_BASE_ADRS_R52_SMMU, */
    /*          AX3000_CSR_BASE_ADRS_R52_SMMU + 0xffff), */
    /* { .name = "user" }, */
};

/* DMA clients, from ax_smmu_ip_2_base_address() / ax_smmu_ip_2_stream_id() */
static const struct {
    const char *name;
    phys_addr_t base;
    u8 sid;
} smmu_clients[] = {
    { "disp",     AX3000_CSR_BASE_DISP_SMMU,    1 },
    { "gpu",      AX3000_CSR_BASE_DISP_SMMU,    0 },
    { "dma",      AX3000_CSR_BASE_ADRS_SMMU,    0 },
    { "fwl",      AX3000_CSR_BASE_FWL_SMMU,     0 },
    { "fwl_m55",  AX3000_CSR_BASE_FWL_SMMU,     1 },
    { "hcp",      AX3000_CSR_BASE_HCP_SMMU,     0 },
    { "ml0_m55",  AX3000_CSR_BASE_ML0_SMMU,     0 },
    { "ml0_npu0", AX3000_CSR_BASE_ML0_SMMU,     1 },
    { "ml0_npu1", AX3000_CSR_BASE_ML0_SMMU,     2 },
    { "ml1_m55",  AX3000_CSR_BASE_ML1_SMMU,     0 },
    { "ml1_npu0", AX3000_CSR_BASE_ML1_SMMU,     1 },
    { "ml1_npu1", AX3000_CSR_BASE_ML1_SMMU,     2 },
    { "ml2_m55",  AX3000_CSR_BASE_ML2_SMMU,     0 },
    { "ml2_npu0", AX3000_CSR_BASE_ML2_SMMU,     1 },
    { "ml2_npu1", AX3000_CSR_BASE_ML2_SMMU,     2 },
    { "ml3_m55",  AX3000_CSR_BASE_ML3_SMMU,     0 },
    { "ml3_npu0", AX3000_CSR_BASE_ML3_SMMU,     1 },
    { "ml3_npu1", AX3000_CSR_BASE_ML3_SMMU,     2 },
    { "pcie_x1",  AX3000_CSR_BASE_PCIE_X1_SMMU, 0 },
    { "pcie_x2",  AX3000_CSR_BASE_PCIE_X2_SMMU, 0 },
    { "emmc",     AX3000_CSR_BASE_SP_SMMU,      0 },
    { "sdio",     AX3000_CSR_BASE_SP_SMMU,      1 },
    { "usb3_0",   AX3000_CSR_BASE_USB_SMMU,     0 },
    { "usb3_1",   AX3000_CSR_BASE_USB_SMMU,     1 },
    { "usb2_0",   AX3000_CSR_BASE_USB_SMMU,     2 },
    { "usb2_1",   AX3000_CSR_BASE_USB_SMMU,     3 },
    { "usb2_2",   AX3000_CSR_BASE_USB_SMMU,     4 },
    { "usb2_3",   AX3000_CSR_BASE_USB_SMMU,     5 },
#ifdef AX3000_CSR_BASE_ADRS_R52_SMMU
    { "r52",      AX3000_CSR_BASE_ADRS_R52_SMMU, 6 },
#endif
};

static struct smmu_dev *smmu_get(uint id)
{
    if (id >= ARRAY_SIZE(smmu_devs) || !smmu_devs[id].base)
        return NULL;

    return &smmu_devs[id];
}

static phys_addr_t smmu_reg(const struct smmu_dev *dev, ulong off)
{
    return dev->base + off;
}

static phys_addr_t smmu_gr1(const struct smmu_dev *dev, ulong off)
{
    return smmu_reg(dev, BIT(dev->pg_shift) + off);
}

static phys_addr_t smmu_cb(const struct smmu_dev *dev, uint cb, ulong off)
{
    return smmu_reg(dev, dev->cb_off + ((ulong)cb << dev->pg_shift) + off);
}

/*
 * Frame layout from IDR0/IDR1. Returns -ENODEV when the block does not look
 * like an SMMUv2 or its context banks lie outside the region.
 */
static int smmu_read_geom(struct smmu_dev *dev)
{
    u32 idr0 = readl(smmu_reg(dev, SMMU_IDR(0)));
    u32 idr1 = readl(smmu_reg(dev, SMMU_IDR(1)));

    dev->pg_shift = idr1 & IDR1_PAGESIZE ? 16 : 12;
    dev->cb_off = (ulong)BIT(FIELD_GET(IDR1_NUMPAGENDXB, idr1) + 1) <<
                  dev->pg_shift;
    dev->num_cb = min3((u32)FIELD_GET(IDR1_NUMCB, idr1),
                       (u32)FIELD_GET(IDR0_NUMSMRG, idr0), (u32)SMMU_MAX_CB);
    dev->sid_bits = FIELD_GET(IDR0_NUMSIDB, idr0);

    if (idr0 == 0xffffffff || !(idr0 & (IDR0_S1TS | IDR0_S2TS)) ||
        !dev->num_cb ||
        (dev->size && dev->cb_off + ((ulong)dev->num_cb << dev->pg_shift) >
         dev->size))
        return -ENODEV;

    return 0;
}

/* ---- Memory shared with the SMMU -------------------------------------- */

/* Zeroed, 4 KiB aligned memory; @size is rounded up to 4 KiB */
static void *smmu_alloc(size_t size)
{
    void *p;

    size = ALIGN(size, SZ_4K);
    p = memalign(max_t(size_t, size, SZ_4K), size);
    if (!p)
        return NULL;

    memset(p, 0, size);
    flush_dcache_range((ulong)p, (ulong)p + size);

    return p;
}

/* Push CPU writes to memory so that the SMMU table walk sees them */
static void smmu_flush(const void *p, size_t size)
{
    ulong start = ALIGN_DOWN((ulong)p, ARCH_DMA_MINALIGN);
    ulong end = ALIGN((ulong)p + size, ARCH_DMA_MINALIGN);

    flush_dcache_range(start, end);
}

/* Free the tables of @cb, or of every context bank when @cb is SMMU_MAX_CB */
static void smmu_free_tables(struct smmu_dev *dev, uint cb)
{
    uint i, n = 0;

    for (i = 0; i < dev->pt_num; i++) {
        if (cb == SMMU_MAX_CB || dev->pt[i].cb == cb)
            free(dev->pt[i].tbl);
        else
            dev->pt[n++] = dev->pt[i];
    }
    dev->pt_num = n;

    for (i = 0; i < SMMU_MAX_CB; i++) {
        if (cb == SMMU_MAX_CB || i == cb) {
            free(dev->pgd[i]);
            dev->pgd[i] = NULL;
        }
    }
}

/* Level 1 table of @cb, allocated on first use */
static u64 *smmu_pgd(struct smmu_dev *dev, uint cb)
{
    if (!dev->pgd[cb])
        dev->pgd[cb] = smmu_alloc(SZ_4K);

    return dev->pgd[cb];
}

/* ---- Software driver steps ---------------------------------------------- */

/* ax_smmu_clear_global_fault_status(): secure and non-secure copies */
static void smmu_clear_global_faults(const struct smmu_dev *dev)
{
    writel(0xffffffff, smmu_reg(dev, SMMU_GFSR));
    writel(0xffffffff, smmu_reg(dev, SMMU_NSGFSR));
}

/*
 * ax_smmu_invalidate_tlb(), followed by a global sync.
 * shortcut: the software driver also writes STLBIALLM; its offset is not in
 * this tree, add it when the register header is available.
 */
static int smmu_invalidate_tlb(const struct smmu_dev *dev)
{
    u32 val;
    int ret;

    writel(0, smmu_reg(dev, SMMU_STLBIALL));
    writel(0, smmu_reg(dev, SMMU_TLBIALLNSNH));
    writel(0, smmu_reg(dev, SMMU_TLBGSYNC));

    ret = readl_poll_sleep_timeout(smmu_reg(dev, SMMU_TLBGSTATUS), val,
                                   !(val & TLBGSTATUS_GSACTIVE), SMMU_POLL_US,
                                   SMMU_TLB_SYNC_TIMEOUT_MS * 1000);
    if (ret)
        printf("SMMU %s: sTLBGSTATUS = 0x%08x, GSACTIVE did not clear\n",
               dev->name, val);

    return ret;
}

/* ax_smmu_config_scr1(): every context bank and SMR group is Secure */
static void smmu_config_scr1(const struct smmu_dev *dev)
{
    phys_addr_t reg = smmu_reg(dev, SMMU_SCR1);

    writel(readl(reg) & SCR1_NS_MASK, reg);
}

/* ax_smmu_clear_enable(): MMU off, hit under previous context fault */
static void smmu_cb_disable(const struct smmu_dev *dev, uint cb)
{
    writel(SCTLR_HUPCF, smmu_cb(dev, cb, CB_SCTLR));
}

/* ax_smmu_clear_faults(): FSR is per context bank page, write 1 to clear */
static void smmu_cb_clear_faults(const struct smmu_dev *dev, uint cb)
{
    writel(0xffffffff, smmu_cb(dev, cb, CB_FSR));
}

/*
 * ax_smmu_config_cb_attribute(), ax_smmu_config_tcr(), ax_smmu_config_ttbr()
 * and ax_smmu_set_enable(), with the driver's own table: TTBR0 = the table
 * of @cb, TTBR1 unused, HYPC off.
 */
static void smmu_cb_setup(const struct smmu_dev *dev, uint cb)
{
    u64 ttbr0 = (u64)(uintptr_t)dev->pgd[cb];
    u32 rgn = dev->cttw ? TCR_RGN_WBWA : 0;

    writel(FIELD_PREP(CBAR_TYPE, CBAR_TYPE_S1_S2BYPASS),
           smmu_gr1(dev, SMMU_CBAR(cb)));
    writel(CBA2R_VA64, smmu_gr1(dev, SMMU_CBA2R(cb)));

    writel(FIELD_PREP(TCR_T0SZ, 64 - dev->va_bits) |
           FIELD_PREP(TCR_IRGN0, rgn) | FIELD_PREP(TCR_ORGN0, rgn) |
           FIELD_PREP(TCR_SH0, TCR_SH_ISH) |
           FIELD_PREP(TCR_TG0, TCR_TG0_4K) | TCR_EPD1,
           smmu_cb(dev, cb, CB_TCR));
    writel(FIELD_PREP(TCR2_PASIZE, dev->oas_enc) |
           FIELD_PREP(TCR2_SEP, TCR2_SEP_UPSTREAM),
           smmu_cb(dev, cb, CB_TCR2));

    writel(lower_32_bits(ttbr0), smmu_cb(dev, cb, CB_TTBR0));
    writel(upper_32_bits(ttbr0), smmu_cb(dev, cb, CB_TTBR0 + 4));
    writel(0, smmu_cb(dev, cb, CB_TTBR1));
    writel(0, smmu_cb(dev, cb, CB_TTBR1 + 4));

    /* The software driver sets every index to 0xff; index 1 is device here */
    writel(MAIR0_VALUE, smmu_cb(dev, cb, CB_MAIR0));
    writel(0, smmu_cb(dev, cb, CB_MAIR1));

    smmu_cb_clear_faults(dev, cb);
    writel(SCTLR_CFIE | SCTLR_CFRE | SCTLR_M, smmu_cb(dev, cb, CB_SCTLR));
}

/* ---- Probe ------------------------------------------------------------- */

static const u8 smmu_addr_bits[] = { 32, 36, 40, 42, 44, 48 };

static u8 smmu_decode_size(u32 enc)
{
    return smmu_addr_bits[min_t(u32, enc, ARRAY_SIZE(smmu_addr_bits) - 1)];
}

static int smmu_probe(uint id, struct ax_mmu_info *info)
{
    struct smmu_dev *dev = smmu_get(id);
    int ret;
    uint i;

    if (!dev || !info)
        return -EINVAL;

    memset(info, 0, sizeof(*info));
    info->name = dev->name;
    info->base = dev->base;
    info->size = dev->size;

    for (i = 0; i < ARRAY_SIZE(info->idr); i++)
        info->idr[i] = readl(smmu_reg(dev, SMMU_IDR(i)));
    info->cr0 = readl(smmu_reg(dev, SMMU_SCR0));
    info->gfsr = readl(smmu_reg(dev, SMMU_GFSR));

    ret = smmu_read_geom(dev);

    info->arch_major = FIELD_GET(IDR7_MAJOR, info->idr[7]);
    info->arch_minor = FIELD_GET(IDR7_MINOR, info->idr[7]);
    info->num_smr = FIELD_GET(IDR0_NUMSMRG, info->idr[0]);
    info->num_cb = FIELD_GET(IDR1_NUMCB, info->idr[1]);
    info->sid_bits = dev->sid_bits;
    info->ubs_bits = FIELD_GET(IDR2_UBS, info->idr[2]) == 0xf ? 64 :
                     smmu_decode_size(FIELD_GET(IDR2_UBS, info->idr[2]));
    info->oas_bits = smmu_decode_size(FIELD_GET(IDR2_OAS, info->idr[2]));
    info->page_size = BIT(dev->pg_shift);
    info->cb_offset = dev->cb_off;
    info->s1ts = info->idr[0] & IDR0_S1TS;
    info->s2ts = info->idr[0] & IDR0_S2TS;
    info->atos = info->s1ts && !(info->idr[0] & IDR0_ATOSNS);
    info->gran4k = info->idr[2] & IDR2_PTFS_4K;
    info->cttw = info->idr[0] & IDR0_CTTW;

    info->initialized = dev->initialized;
    info->va_bits = dev->va_bits;

    return ret;
}

/* ---- Streams ----------------------------------------------------------- */

/*
 * ax_smmu_init_stream() per stream: CB off, SMR, S2CR, CB attributes, TCR,
 * TTBR, MAIR, CB on. The CB is set up before the SMR becomes valid, so no
 * transaction reaches a half-programmed context bank.
 */
static int smmu_set_stream(uint id, uint cb, u32 sid,
                           enum ax_mmu_stream_mode mode)
{
    static const u8 s2cr_type[] = {
        [AX_MMU_STREAM_BYPASS] = S2CR_TYPE_BYPASS,
        [AX_MMU_STREAM_FAULT] = S2CR_TYPE_FAULT,
        [AX_MMU_STREAM_TRANSLATE] = S2CR_TYPE_TRANS,
        [AX_MMU_STREAM_OFF] = S2CR_TYPE_BYPASS,
    };
    struct smmu_dev *dev = smmu_get(id);

    if (!dev || mode > AX_MMU_STREAM_OFF)
        return -EINVAL;
    if (!dev->initialized)
        return -ENXIO;
    if (cb >= dev->num_cb || sid > FIELD_MAX(SMR_ID) ||
        (dev->sid_bits && sid >= BIT(dev->sid_bits)))
        return -ERANGE;
    if (mode == AX_MMU_STREAM_TRANSLATE && !dev->s1)
        return -EOPNOTSUPP;
    if (mode == AX_MMU_STREAM_TRANSLATE && !smmu_pgd(dev, cb))
        return -ENOMEM;

    writel(0, smmu_reg(dev, SMMU_SMR(cb)));
    smmu_cb_disable(dev, cb);

    if (mode == AX_MMU_STREAM_TRANSLATE)
        smmu_cb_setup(dev, cb);

    writel(S2CR_PRESET | FIELD_PREP(S2CR_TYPE, s2cr_type[mode]) |
           FIELD_PREP(S2CR_CBNDX, cb), smmu_reg(dev, SMMU_S2CR(cb)));
    if (mode != AX_MMU_STREAM_OFF)
        writel(SMR_VALID | SMR_SID_IGNORE | sid, smmu_reg(dev, SMMU_SMR(cb)));

    return smmu_invalidate_tlb(dev);
}

/* ---- Stage 1 translation table ----------------------------------------- */

static u64 *smmu_pt_next(struct smmu_dev *dev, uint cb, u64 *ent, bool alloc)
{
    u64 val = le64_to_cpu(*ent);
    u64 *tbl;

    if (val & PT_VALID) {
        if (!(val & PT_TABLE))
            return NULL;    /* a block is mapped here */
        return (u64 *)(uintptr_t)(val & PT_ADDR);
    }

    if (!alloc || dev->pt_num >= SMMU_PT_MAX_TABLES)
        return NULL;

    tbl = smmu_alloc(SZ_4K);
    if (!tbl)
        return NULL;

    dev->pt[dev->pt_num].tbl = tbl;
    dev->pt[dev->pt_num++].cb = cb;
    *ent = cpu_to_le64(((u64)(uintptr_t)tbl & PT_ADDR) | PT_TABLE | PT_VALID);
    smmu_flush(ent, sizeof(*ent));

    return tbl;
}

/* Stage 1 has no write-only: read is always allowed */
static u64 smmu_pt_leaf_attr(u32 prot)
{
    u64 attr = PT_AF | PT_VALID | PT_AP_EL0 | PT_PXN;

    if (!(prot & AX_MMU_PROT_WRITE))
        attr |= PT_AP_RO;
    if (!(prot & AX_MMU_PROT_EXEC))
        attr |= PT_UXN;
    if (prot & AX_MMU_PROT_DEVICE)
        attr |= FIELD_PREP(PT_ATTRIDX, MAIR_IDX_DEVICE);
    else
        attr |= FIELD_PREP(PT_ATTRIDX, MAIR_IDX_NORMAL) |
                FIELD_PREP(PT_SH, PT_SH_ISH);

    return attr;
}

/* Map one leaf at @iova, as large as alignment and @size allow */
static int smmu_map_one(struct smmu_dev *dev, uint cb, u64 iova, u64 pa,
                        u64 size, u64 attr, u64 *done)
{
    u64 *ent = &dev->pgd[cb][iova >> PT_L1_SHIFT];
    u64 *tbl;

    if (!((iova | pa) & (SZ_1G - 1)) && size >= SZ_1G) {
        *done = SZ_1G;
    } else {
        tbl = smmu_pt_next(dev, cb, ent, true);
        if (!tbl)
            return -ENOMEM;
        ent = &tbl[(iova >> PT_L2_SHIFT) & (PT_ENTRIES - 1)];

        if (!((iova | pa) & (SZ_2M - 1)) && size >= SZ_2M) {
            *done = SZ_2M;
        } else {
            tbl = smmu_pt_next(dev, cb, ent, true);
            if (!tbl)
                return -ENOMEM;
            ent = &tbl[(iova >> PT_L3_SHIFT) & (PT_ENTRIES - 1)];
            attr |= PT_TABLE;   /* level 3: page descriptor */
            *done = SZ_4K;
        }
    }

    if (le64_to_cpu(*ent) & PT_VALID)
        return -EEXIST;

    *ent = cpu_to_le64((pa & PT_ADDR) | attr);
    smmu_flush(ent, sizeof(*ent));

    return 0;
}

static int smmu_map(uint id, uint cb, u64 iova, u64 pa, u64 size, u32 prot)
{
    struct smmu_dev *dev = smmu_get(id);
    u64 attr, done = 0;
    int ret = 0;

    if (!dev)
        return -EINVAL;
    if (!dev->initialized)
        return -ENXIO;
    if (!dev->s1)
        return -EOPNOTSUPP;
    if (cb >= dev->num_cb)
        return -ERANGE;
    if (!size || ((iova | pa | size) & (SZ_4K - 1)) ||
        !(prot & AX_MMU_PROT_READ))
        return -EINVAL;
    if (iova + size < iova || iova + size > BIT_ULL(dev->va_bits) ||
        pa + size < pa || pa + size > BIT_ULL(smmu_decode_size(dev->oas_enc)))
        return -ERANGE;
    if (!smmu_pgd(dev, cb))
        return -ENOMEM;

    attr = smmu_pt_leaf_attr(prot);
    while (size && !ret) {
        ret = smmu_map_one(dev, cb, iova, pa, size, attr, &done);
        iova += done;
        pa += done;
        size -= ret ? 0 : done;
    }
    if (ret == -ENOMEM)
        printf("SMMU %s: no table left, or a block is in the way\n",
               dev->name);

    /* Nothing was valid here before, but drop any cached walk anyway */
    return smmu_invalidate_tlb(dev) ?: ret;
}

/*
 * The level 1 table stays allocated (empty) because an enabled context bank
 * may still point at it.
 */
static int smmu_unmap_all(uint id, uint cb)
{
    struct smmu_dev *dev = smmu_get(id);
    u64 *pgd;
    int ret;

    if (!dev)
        return -EINVAL;
    if (!dev->initialized)
        return -ENXIO;
    if (cb >= dev->num_cb)
        return -ERANGE;
    if (!dev->pgd[cb])
        return 0;

    memset(dev->pgd[cb], 0, SZ_4K);
    smmu_flush(dev->pgd[cb], SZ_4K);
    ret = smmu_invalidate_tlb(dev);
    if (ret)
        return ret;

    /* Free the lower tables only after the TLB no longer holds walks */
    pgd = dev->pgd[cb];
    dev->pgd[cb] = NULL;
    smmu_free_tables(dev, cb);
    dev->pgd[cb] = pgd;

    return 0;
}

static int smmu_lookup(uint id, uint cb, u64 iova, u64 *pa, u64 *size,
                       u32 *prot)
{
    struct smmu_dev *dev = smmu_get(id);
    u64 *tbl, val, sz;
    uint shift;

    if (!dev || !pa)
        return -EINVAL;
    if (!dev->initialized)
        return -ENXIO;
    if (!dev->s1)
        return -EOPNOTSUPP;
    if (cb >= dev->num_cb || iova >= BIT_ULL(dev->va_bits))
        return -ERANGE;
    if (!dev->pgd[cb])
        return -ENOENT;

    tbl = dev->pgd[cb];
    for (shift = PT_L1_SHIFT; ; shift -= 9) {
        uint idx = shift == PT_L1_SHIFT ? iova >> shift :
                   (iova >> shift) & (PT_ENTRIES - 1);

        val = le64_to_cpu(tbl[idx]);
        sz = BIT_ULL(shift);
        if (!(val & PT_VALID))
            return -ENOENT;
        if (shift == PT_L3_SHIFT || !(val & PT_TABLE))
            break;
        tbl = (u64 *)(uintptr_t)(val & PT_ADDR);
    }

    *pa = (val & PT_ADDR & ~(sz - 1)) | (iova & (sz - 1));
    if (size)
        *size = sz;
    if (prot) {
        *prot = AX_MMU_PROT_READ;
        if (!(val & PT_AP_RO))
            *prot |= AX_MMU_PROT_WRITE;
        if (!(val & PT_UXN))
            *prot |= AX_MMU_PROT_EXEC;
        if (FIELD_GET(PT_ATTRIDX, val) == MAIR_IDX_DEVICE)
            *prot |= AX_MMU_PROT_DEVICE;
    }

    return 0;
}

/* ---- Hardware translation (ATOS) --------------------------------------- */

static int smmu_translate(uint id, uint cb, u64 iova, bool write, u64 *pa,
                          u64 *par)
{
    struct smmu_dev *dev = smmu_get(id);
    u64 val;
    u32 atsr;
    int ret;

    if (!dev || !pa)
        return -EINVAL;
    if (!dev->initialized)
        return -ENXIO;
    if (cb >= dev->num_cb)
        return -ERANGE;
    if ((readl(smmu_reg(dev, SMMU_IDR(0))) & (IDR0_S1TS | IDR0_ATOSNS)) !=
        IDR0_S1TS)
        return -EOPNOTSUPP;

    writeq(iova & ~(u64)(SZ_4K - 1),
           smmu_cb(dev, cb, write ? CB_ATS1PW : CB_ATS1PR));
    ret = readl_poll_sleep_timeout(smmu_cb(dev, cb, CB_ATSR), atsr,
                                   !(atsr & ATSR_ACTIVE), SMMU_POLL_US,
                                   SMMU_ATOS_TIMEOUT_MS * 1000);
    if (ret) {
        printf("SMMU %s: CB%u_ATSR = 0x%08x, ACTIVE did not clear\n",
               dev->name, cb, atsr);
        return ret;
    }

    val = readq(smmu_cb(dev, cb, CB_PAR));
    if (par)
        *par = val;
    if (val & PAR_F)
        return -EFAULT;

    *pa = (val & PAR_PA) | (iova & (SZ_4K - 1));

    return 0;
}

/* ---- Faults ------------------------------------------------------------ */

static int smmu_read_fault(uint id, struct ax_mmu_fault *f)
{
    struct smmu_dev *dev = smmu_get(id);
    u32 fsr;
    uint cb;

    if (!dev || !f)
        return -EINVAL;
    if (smmu_read_geom(dev))
        return -ENODEV;

    memset(f, 0, sizeof(*f));

    fsr = readl(smmu_reg(dev, SMMU_GFSR));
    if (fsr) {
        f->global = true;
        f->fsr = fsr;
        f->far = readq(smmu_reg(dev, SMMU_GFAR));
        f->fsynr0 = readl(smmu_reg(dev, SMMU_GFSYNR0));
        f->sid = FIELD_GET(GFSYNR1_SID, readl(smmu_reg(dev, SMMU_GFSYNR1)));
        writel(fsr, smmu_reg(dev, SMMU_GFSR));
        return 1;
    }

    for (cb = 0; cb < dev->num_cb; cb++) {
        fsr = readl(smmu_cb(dev, cb, CB_FSR));
        if (!fsr)
            continue;

        f->cb = cb;
        f->fsr = fsr;
        f->far = readq(smmu_cb(dev, cb, CB_FAR));
        f->fsynr0 = readl(smmu_cb(dev, cb, CB_FSYNR0));
        f->sid = FIELD_GET(CBFRSYNRA_SID,
                           readl(smmu_gr1(dev, SMMU_CBFRSYNRA(cb))));
        writel(fsr, smmu_cb(dev, cb, CB_FSR));
        return 1;
    }

    return 0;
}

static int smmu_set_usf(uint id, bool fault)
{
    struct smmu_dev *dev = smmu_get(id);
    phys_addr_t reg;

    if (!dev)
        return -EINVAL;

    reg = smmu_reg(dev, SMMU_SCR0);
    writel(fault ? readl(reg) | SCR0_USFCFG : readl(reg) & ~SCR0_USFCFG, reg);

    return 0;
}

/* ---- Init / deinit ----------------------------------------------------- */

/* Every SMR off, every CB off; the SMMU is left as sCR0 has it */
static void smmu_reset_streams(const struct smmu_dev *dev)
{
    uint cb;

    for (cb = 0; cb < dev->num_cb; cb++) {
        writel(0, smmu_reg(dev, SMMU_SMR(cb)));
        writel(S2CR_PRESET | FIELD_PREP(S2CR_TYPE, S2CR_TYPE_BYPASS),
               smmu_reg(dev, SMMU_S2CR(cb)));
        smmu_cb_disable(dev, cb);
        smmu_cb_clear_faults(dev, cb);
    }
}

static int smmu_deinit(uint id)
{
    struct smmu_dev *dev = smmu_get(id);
    int ret;

    if (!dev)
        return -EINVAL;
    if (!dev->initialized)
        return 0;

    writel(readl(smmu_reg(dev, SMMU_SCR0)) | SCR0_CLIENTPD,
           smmu_reg(dev, SMMU_SCR0));
    smmu_reset_streams(dev);
    ret = smmu_invalidate_tlb(dev);
    dev->initialized = false;

    /* A walk may still be in flight when the TLB sync did not finish */
    if (!ret)
        smmu_free_tables(dev, SMMU_MAX_CB);

    return ret;
}

/*
 * The global part of ax_smmu_init_stream(): clear global faults, invalidate
 * TLBs, sCR1, then sCR0. Unlike the software driver, sCR0.USFCFG is left at
 * 0 so that the clients that are not set up keep working (see set_usf).
 */
static int smmu_init(uint id)
{
    struct smmu_dev *dev = smmu_get(id);
    struct ax_mmu_info info;
    int ret;

    if (!dev)
        return -EINVAL;

    ret = smmu_probe(id, &info);
    if (ret) {
        printf("SMMU %s: no SMMUv2 at 0x%llx (IDR0 0x%08x, IDR1 0x%08x)\n",
               dev->name, (u64)dev->base, info.idr[0], info.idr[1]);
        return ret;
    }

    ret = smmu_deinit(id);
    if (ret)
        return ret;

    dev->oas_enc = min_t(u32, FIELD_GET(IDR2_OAS, info.idr[2]),
                         ARRAY_SIZE(smmu_addr_bits) - 1);
    dev->va_bits = clamp_t(uint, info.ubs_bits, SMMU_VA_BITS_MIN,
                           SMMU_VA_BITS_MAX);
    dev->cttw = info.cttw;

    smmu_clear_global_faults(dev);
    ret = smmu_invalidate_tlb(dev);
    if (ret)
        return ret;
    smmu_config_scr1(dev);
    smmu_reset_streams(dev);

    /* Stage 1 needs the AArch64 4 KiB granule */
    dev->s1 = info.s1ts && info.gran4k;

    writel(readl(smmu_reg(dev, SMMU_SCR0)) & ~(SCR0_CLIENTPD | SCR0_USFCFG),
           smmu_reg(dev, SMMU_SCR0));
    dev->initialized = true;

    return 0;
}

/* ---- Self test --------------------------------------------------------- */

static int smmu_bist_step(const char *what, int ret)
{
    printf("  %-44s %s", what, ret ? "FAIL" : "PASS");
    if (ret)
        printf(" (%d)", ret);
    printf("\n");

    return ret;
}

/* Map a page and a block, walk them in software and in hardware */
static int smmu_bist_s1(uint id, struct smmu_dev *dev, bool atos)
{
    static const struct {
        u64 iova;
        u64 pa;
        u64 size;
    } maps[] = {
        { 0x10000000, 0x20000000, SZ_4K },
        { 0x10200000, 0x20400000, SZ_2M },
    };
    uint cb = dev->num_cb - 1;          /* least likely to be in use */
    u32 sid = FIELD_MAX(SMR_ID) >> 5;   /* SID bits 14:10 are ignored */
    u64 pa, par, off = 0x123;
    uint i;
    int ret = 0;

    if (dev->sid_bits)
        sid &= BIT(dev->sid_bits) - 1;

    for (i = 0; i < ARRAY_SIZE(maps) && !ret; i++)
        ret = smmu_map(id, cb, maps[i].iova, maps[i].pa, maps[i].size,
                       AX_MMU_PROT_READ | AX_MMU_PROT_WRITE);
    if (smmu_bist_step("stage 1 map (4 KiB page, 2 MiB block)", ret))
        goto out;

    for (i = 0; i < ARRAY_SIZE(maps) && !ret; i++) {
        ret = smmu_lookup(id, cb, maps[i].iova + off, &pa, NULL, NULL);
        if (!ret && pa != maps[i].pa + off)
            ret = -EIO;
    }
    if (!ret && smmu_lookup(id, cb, maps[0].iova + SZ_4K, &pa, NULL, NULL) !=
        -ENOENT)
        ret = -EIO;
    if (smmu_bist_step("stage 1 software table walk", ret))
        goto out;

    ret = smmu_set_stream(id, cb, sid, AX_MMU_STREAM_TRANSLATE);
    if (smmu_bist_step("stream to context bank (SMR, S2CR, CB)", ret))
        goto out;

    if (!atos) {
        printf("  %-44s SKIP (no ATOS)\n", "hardware translation (ATOS)");
        goto out;
    }

    for (i = 0; i < ARRAY_SIZE(maps) && !ret; i++) {
        ret = smmu_translate(id, cb, maps[i].iova + off, false, &pa, &par);
        if (ret == -EFAULT)
            printf("SMMU %s: ATOS fault, PAR 0x%016llx\n", dev->name, par);
        else if (!ret && pa != maps[i].pa + off) {
            printf("SMMU %s: ATOS 0x%llx -> 0x%llx, expected 0x%llx\n",
                   dev->name, maps[i].iova + off, pa, maps[i].pa + off);
            ret = -EIO;
        }
    }
    if (smmu_bist_step("hardware translation (ATOS)", ret))
        goto out;

    /* An address that is not mapped must fault */
    ret = smmu_translate(id, cb, maps[0].iova + SZ_4K, false, &pa, &par);
    ret = ret == -EFAULT ? 0 : (ret ?: -EIO);
    smmu_bist_step("ATOS fault on an unmapped address", ret);

out:
    smmu_set_stream(id, cb, sid, AX_MMU_STREAM_OFF);
    smmu_unmap_all(id, cb);

    return ret;
}

/*
 * Self test without an upstream device:
 *   1. ID registers describe an SMMUv2;
 *   2. bring-up and TLB invalidate + sync;
 *   3. stage 1 table build and walk, hardware translation when ATOS exists;
 *   4. no global or context fault is left.
 * The SMMU is disabled again at the end unless it was initialised before.
 */
static int smmu_bist(uint id)
{
    struct smmu_dev *dev = smmu_get(id);
    struct ax_mmu_info info;
    struct ax_mmu_fault f;
    bool was_init;
    int ret, rc;

    if (!dev)
        return -EINVAL;

    was_init = dev->initialized;

    ret = smmu_bist_step("ID registers", smmu_probe(id, &info));
    if (ret)
        return ret;

    if (!was_init) {
        ret = smmu_bist_step("bring-up (faults, TLB, sCR1, SMR, sCR0)",
                             smmu_init(id));
        if (ret)
            return ret;
    }

    ret = smmu_bist_step("TLB invalidate and sync", smmu_invalidate_tlb(dev));

    if (!ret && dev->s1)
        ret = smmu_bist_s1(id, dev, info.atos);
    else if (!ret)
        printf("  %-44s SKIP (not supported)\n", "stage 1");

    if (!ret) {
        rc = smmu_read_fault(id, &f);
        if (rc > 0) {
            printf("SMMU %s: %s fault FSR 0x%08x SID %u\n", dev->name,
                   f.global ? "global" : "context", f.fsr, f.sid);
            rc = -EIO;
        }
        ret = smmu_bist_step("no fault recorded", rc);
    }

    if (!was_init) {
        rc = smmu_bist_step("disable", smmu_deinit(id));
        ret = ret ?: rc;
    }

    return ret;
}

/* ---- Instance table ops ------------------------------------------------ */

static int smmu_count(void)
{
    return ARRAY_SIZE(smmu_devs);
}

static const char *smmu_name(uint id)
{
    return id < ARRAY_SIZE(smmu_devs) ? smmu_devs[id].name : NULL;
}

static int smmu_set_base(uint id, phys_addr_t base)
{
    struct smmu_dev *dev;

    if (id >= ARRAY_SIZE(smmu_devs) || !base || (base & (SZ_4K - 1)))
        return -EINVAL;

    dev = &smmu_devs[id];
    if (dev->initialized)
        return -EBUSY;

    dev->base = base;
    dev->size = 0;

    return 0;
}

/* -ENODEV when the client's SMMU is not in smmu_devs[] */
static int smmu_client(uint idx, struct ax_mmu_client *client)
{
    uint i;

    if (idx >= ARRAY_SIZE(smmu_clients))
        return -ENOENT;

    client->name = smmu_clients[idx].name;
    client->sid = smmu_clients[idx].sid;
    for (i = 0; i < ARRAY_SIZE(smmu_devs); i++) {
        if (smmu_devs[i].base == smmu_clients[idx].base) {
            client->smmu = i;
            return 0;
        }
    }

    return -ENODEV;
}

struct ax_mmu_ops mmu = {
    .count = smmu_count,
    .name = smmu_name,
    .set_base = smmu_set_base,
    .client = smmu_client,

    .probe = smmu_probe,
    .init = smmu_init,
    .deinit = smmu_deinit,
    .set_usf = smmu_set_usf,

    .set_stream = smmu_set_stream,
    .map = smmu_map,
    .unmap_all = smmu_unmap_all,
    .lookup = smmu_lookup,
    .translate = smmu_translate,

    .read_fault = smmu_read_fault,

    .bist = smmu_bist,
};

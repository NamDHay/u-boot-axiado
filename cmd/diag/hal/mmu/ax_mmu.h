/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * System MMU (Arm SMMUv2, MMU-500) diagnostics HAL
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * An SMMU sits between DMA-capable devices and memory. Every transaction
 * carries a StreamID (SID). A Stream Match Register (SMR) matches the SID,
 * and its Stream-to-Context Register (S2CR) lets the transaction through
 * (bypass), faults it, or sends it to a context bank (CB) that translates
 * the address with a stage 1 table (IOVA -> PA).
 *
 * As in the Axiado software SMMU driver, SMR, S2CR and CB use the same index:
 * a stream is set up "on CB n". Each CB has its own stage 1 table.
 *
 * An instance is selected by its index (see ax_mmu_count() and
 * ax_mmu_name()).
 */

#ifndef __AX_MMU_H
#define __AX_MMU_H

#include <linux/bitops.h>
#include <linux/errno.h>
#include <linux/types.h>

/* What the SMMU does with the transactions of one stream */
enum ax_mmu_stream_mode {
    AX_MMU_STREAM_BYPASS,       /* S2CR bypass: pass through untranslated */
    AX_MMU_STREAM_FAULT,        /* S2CR fault: terminate, global fault */
    AX_MMU_STREAM_TRANSLATE,    /* S2CR to the CB: stage 1 translation */
    AX_MMU_STREAM_OFF,          /* SMR invalid: treated as unmatched */
};

/* ax_mmu_map() permissions and memory type */
#define AX_MMU_PROT_READ    BIT(0)
#define AX_MMU_PROT_WRITE   BIT(1)
#define AX_MMU_PROT_EXEC    BIT(2)
#define AX_MMU_PROT_DEVICE  BIT(3)  /* device memory instead of normal */

/* ID register values and the current state of one instance */
struct ax_mmu_info {
    const char *name;
    phys_addr_t base;
    ulong size;             /* register region size, 0 = not known */

    u32 idr[8];             /* SMMU_IDR0..7 */
    u32 cr0;                /* SMMU_sCR0 */
    u32 gfsr;               /* SMMU_sGFSR */

    u8 arch_major;          /* SMMUv<arch_major>.<arch_minor> (IDR7) */
    u8 arch_minor;
    u16 num_smr;            /* stream match register groups */
    u8 num_cb;              /* context banks */
    u8 sid_bits;
    u8 ubs_bits;            /* upstream (input) address width */
    u8 oas_bits;            /* output (physical) address width */
    u32 page_size;          /* register page size */
    ulong cb_offset;        /* offset of the context bank space */
    bool s1ts;              /* stage 1 supported */
    bool s2ts;              /* stage 2 supported */
    bool atos;              /* address translation operations supported */
    bool gran4k;
    bool cttw;              /* coherent table walk */

    bool initialized;       /* ax_mmu_init() done */
    u8 va_bits;             /* input address width of the stage 1 table */
};

/* One recorded fault: a global fault or a context bank fault */
struct ax_mmu_fault {
    bool global;            /* sGFSR, else CBn_FSR of @cb */
    u8 cb;
    u32 fsr;                /* sGFSR or CBn_FSR as read */
    u64 far;                /* faulting address */
    u32 fsynr0;
    u32 sid;                /* sGFSYNR1 or CBFRSYNRAn StreamID */
};

/* A DMA client of an SMMU and its StreamID */
struct ax_mmu_client {
    const char *name;
    uint smmu;              /* instance index */
    u32 sid;
};

struct ax_mmu_ops {
    int (*count)(void);
    const char *(*name)(uint id);
    int (*set_base)(uint id, phys_addr_t base);
    int (*client)(uint idx, struct ax_mmu_client *client);

    int (*probe)(uint id, struct ax_mmu_info *info);
    int (*init)(uint id);
    int (*deinit)(uint id);
    int (*set_usf)(uint id, bool fault);

    int (*set_stream)(uint id, uint cb, u32 sid, enum ax_mmu_stream_mode mode);
    int (*map)(uint id, uint cb, u64 iova, u64 pa, u64 size, u32 prot);
    int (*unmap_all)(uint id, uint cb);
    int (*lookup)(uint id, uint cb, u64 iova, u64 *pa, u64 *size, u32 *prot);
    int (*translate)(uint id, uint cb, u64 iova, bool write, u64 *pa,
                     u64 *par);

    int (*read_fault)(uint id, struct ax_mmu_fault *fault);

    int (*bist)(uint id);
};

extern struct ax_mmu_ops mmu;

/* Number of SMMU instances the driver knows */
static inline int ax_mmu_count(void)
{
    if (!mmu.count)
        return -ENOSYS;

    return mmu.count();
}

/* Instance name, NULL when @id is out of range */
static inline const char *ax_mmu_name(uint id)
{
    if (!mmu.name)
        return NULL;

    return mmu.name(id);
}

/* Change the register base of an instance (for a block not in the table) */
static inline int ax_mmu_set_base(uint id, phys_addr_t base)
{
    if (!mmu.set_base)
        return -ENOSYS;

    return mmu.set_base(id, base);
}

/* DMA client @idx: its SMMU and StreamID. -ENOENT after the last one. */
static inline int ax_mmu_client(uint idx, struct ax_mmu_client *client)
{
    if (!mmu.client)
        return -ENOSYS;

    return mmu.client(idx, client);
}

/*
 * Read the ID registers and the current state; changes nothing. Returns
 * -ENODEV, with @info still filled, when the block is not an SMMUv2.
 */
static inline int ax_mmu_probe(uint id, struct ax_mmu_info *info)
{
    if (!mmu.probe)
        return -ENOSYS;

    return mmu.probe(id, info);
}

/*
 * Clear faults and TLBs, turn every SMR and CB off and enable the SMMU.
 * Unmatched streams then bypass (see ax_mmu_set_usf()).
 */
static inline int ax_mmu_init(uint id)
{
    if (!mmu.init)
        return -ENOSYS;

    return mmu.init(id);
}

/* Disable the SMMU (sCR0.CLIENTPD): every transaction bypasses */
static inline int ax_mmu_deinit(uint id)
{
    if (!mmu.deinit)
        return -ENOSYS;

    return mmu.deinit(id);
}

/* Unidentified (unmatched) streams: fault (sCR0.USFCFG = 1) or bypass */
static inline int ax_mmu_set_usf(uint id, bool fault)
{
    if (!mmu.set_usf)
        return -ENOSYS;

    return mmu.set_usf(id, fault);
}

/* Program SMR/S2CR @cb for @sid and, for translate, context bank @cb */
static inline int ax_mmu_set_stream(uint id, uint cb, u32 sid,
                                    enum ax_mmu_stream_mode mode)
{
    if (!mmu.set_stream)
        return -ENOSYS;

    return mmu.set_stream(id, cb, sid, mode);
}

/* Map @size bytes at @iova to @pa in the table of CB @cb (4 KiB aligned) */
static inline int ax_mmu_map(uint id, uint cb, u64 iova, u64 pa, u64 size,
                             u32 prot)
{
    if (!mmu.map)
        return -ENOSYS;

    return mmu.map(id, cb, iova, pa, size, prot);
}

/* Drop every mapping of CB @cb */
static inline int ax_mmu_unmap_all(uint id, uint cb)
{
    if (!mmu.unmap_all)
        return -ENOSYS;

    return mmu.unmap_all(id, cb);
}

/* Software walk of the table of CB @cb. -ENOENT when @iova is not mapped. */
static inline int ax_mmu_lookup(uint id, uint cb, u64 iova, u64 *pa,
                                u64 *size, u32 *prot)
{
    if (!mmu.lookup)
        return -ENOSYS;

    return mmu.lookup(id, cb, iova, pa, size, prot);
}

/*
 * Let context bank @cb translate @iova in hardware (ATS1PR/ATS1PW). -EFAULT
 * when the translation faults; @par then holds the raw CBn_PAR value.
 * -EOPNOTSUPP when the SMMU has no ATOS.
 */
static inline int ax_mmu_translate(uint id, uint cb, u64 iova, bool write,
                                   u64 *pa, u64 *par)
{
    if (!mmu.translate)
        return -ENOSYS;

    return mmu.translate(id, cb, iova, write, pa, par);
}

/* Read and clear one fault. Returns 1 with @fault filled, 0 when none. */
static inline int ax_mmu_read_fault(uint id, struct ax_mmu_fault *fault)
{
    if (!mmu.read_fault)
        return -ENOSYS;

    return mmu.read_fault(id, fault);
}

/* Self test that needs no upstream device, see the driver for the steps */
static inline int ax_mmu_bist(uint id)
{
    if (!mmu.bist)
        return -ENOSYS;

    return mmu.bist(id);
}

#endif /* __AX_MMU_H */

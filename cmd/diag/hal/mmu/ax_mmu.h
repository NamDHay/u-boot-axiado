/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_MMU_H
#define __AX_MMU_H

#include <linker_lists.h>
#include <stdbool.h>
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


#define AX_MMU_MAX	16

struct ax_mmu_ctrl;
struct ax_mmu_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_mmu_driver {
	const char *name;
	const struct ax_mmu_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_mmu_desc {
	uint id;
	phys_addr_t base;
	const char *name;				/* "dma", "usb", ... */
	ulong size;					/* register region size, 0 = not known */
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_mmu_driver *drv;
};

/* Runtime instance */
struct ax_mmu_ctrl {
	const struct ax_mmu_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_MMU_DESC(_id, _name, _base, _size, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_mmu_desc, mmu_##_id, ax_mmu_desc) = {	\
		.id = (_id), .name = (_name), .base = (_base), .size = (_size), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_mmu_ctrl *ax_mmu_get(uint id);	/* NULL: no controller/driver */
int ax_mmu_list(void);				/* print id -> driver map */

#define AX_MMU_CALL(id, op, ...)					\
({								\
	struct ax_mmu_ctrl *__c = ax_mmu_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

/* A DMA client of an SMMU: StreamID and the base of the SMMU that serves it */
struct ax_mmu_client_desc {
    uint idx;
    const char *name;
    phys_addr_t smmu_base;
    u8 sid;
};

#define AX_MMU_CLIENT(_idx, _name, _smmu_base, _sid)                    \
    ll_entry_declare(struct ax_mmu_client_desc, mmu_client_##_name,     \
                     ax_mmu_client_desc) = {                            \
        .idx = (_idx), .name = #_name, .smmu_base = (_smmu_base),       \
        .sid = (_sid),                                                  \
    }

struct ax_mmu_ops {
    int (*probe)(struct ax_mmu_ctrl *c);    /* once, on first use; optional */
    int (*set_base)(struct ax_mmu_ctrl *c, phys_addr_t base);

    int (*read_info)(struct ax_mmu_ctrl *c, struct ax_mmu_info *info);
    int (*init)(struct ax_mmu_ctrl *c);
    int (*deinit)(struct ax_mmu_ctrl *c);
    int (*set_usf)(struct ax_mmu_ctrl *c, bool fault);

    int (*set_stream)(struct ax_mmu_ctrl *c, uint cb, u32 sid,
                      enum ax_mmu_stream_mode mode);
    int (*map)(struct ax_mmu_ctrl *c, uint cb, u64 iova, u64 pa, u64 size,
               u32 prot);
    int (*unmap_all)(struct ax_mmu_ctrl *c, uint cb);
    int (*lookup)(struct ax_mmu_ctrl *c, uint cb, u64 iova, u64 *pa,
                  u64 *size, u32 *prot);
    int (*translate)(struct ax_mmu_ctrl *c, uint cb, u64 iova, bool write,
                     u64 *pa, u64 *par);

    int (*read_fault)(struct ax_mmu_ctrl *c, struct ax_mmu_fault *fault);

    int (*bist)(struct ax_mmu_ctrl *c);
};

/* Number of SMMU instances the SoC has */
int ax_mmu_count(void);

/* Instance name, NULL when @id is not mapped */
const char *ax_mmu_name(uint id);

/* DMA client @idx: its SMMU and StreamID. -ENOENT after the last one. */
int ax_mmu_client(uint idx, struct ax_mmu_client *client);

/* Change the register base of an instance (for a block not in the table) */
static inline int ax_mmu_set_base(uint id, phys_addr_t base)
{ return AX_MMU_CALL(id, set_base, base); }

/*
 * Read the ID registers and the current state; changes nothing. Returns
 * -ENODEV, with @info still filled, when the block is not an SMMUv2.
 */
static inline int ax_mmu_probe(uint id, struct ax_mmu_info *info)
{ return AX_MMU_CALL(id, read_info, info); }

/*
 * Clear faults and TLBs, turn every SMR and CB off and enable the SMMU.
 * Unmatched streams then bypass (see ax_mmu_set_usf()).
 */
static inline int ax_mmu_init(uint id)
{ return AX_MMU_CALL(id, init); }

/* Disable the SMMU (sCR0.CLIENTPD): every transaction bypasses */
static inline int ax_mmu_deinit(uint id)
{ return AX_MMU_CALL(id, deinit); }

/* Unidentified (unmatched) streams: fault (sCR0.USFCFG = 1) or bypass */
static inline int ax_mmu_set_usf(uint id, bool fault)
{ return AX_MMU_CALL(id, set_usf, fault); }

/* Program SMR/S2CR @cb for @sid and, for translate, context bank @cb */
static inline int ax_mmu_set_stream(uint id, uint cb, u32 sid,
                                    enum ax_mmu_stream_mode mode)
{ return AX_MMU_CALL(id, set_stream, cb, sid, mode); }

/* Map @size bytes at @iova to @pa in the table of CB @cb (4 KiB aligned) */
static inline int ax_mmu_map(uint id, uint cb, u64 iova, u64 pa, u64 size,
                             u32 prot)
{ return AX_MMU_CALL(id, map, cb, iova, pa, size, prot); }

/* Drop every mapping of CB @cb */
static inline int ax_mmu_unmap_all(uint id, uint cb)
{ return AX_MMU_CALL(id, unmap_all, cb); }

/* Software walk of the table of CB @cb. -ENOENT when @iova is not mapped. */
static inline int ax_mmu_lookup(uint id, uint cb, u64 iova, u64 *pa,
                                u64 *size, u32 *prot)
{ return AX_MMU_CALL(id, lookup, cb, iova, pa, size, prot); }

/*
 * Let context bank @cb translate @iova in hardware (ATS1PR/ATS1PW). -EFAULT
 * when the translation faults; @par then holds the raw CBn_PAR value.
 * -EOPNOTSUPP when the SMMU has no ATOS.
 */
static inline int ax_mmu_translate(uint id, uint cb, u64 iova, bool write,
                                   u64 *pa, u64 *par)
{ return AX_MMU_CALL(id, translate, cb, iova, write, pa, par); }

/* Read and clear one fault. Returns 1 with @fault filled, 0 when none. */
static inline int ax_mmu_read_fault(uint id, struct ax_mmu_fault *fault)
{ return AX_MMU_CALL(id, read_fault, fault); }

/* Self test that needs no upstream device, see the driver for the steps */
static inline int ax_mmu_bist(uint id)
{ return AX_MMU_CALL(id, bist); }

#endif /* __AX_MMU_H */

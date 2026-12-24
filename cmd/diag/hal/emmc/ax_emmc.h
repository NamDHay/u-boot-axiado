/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __EMMC_H
#define __EMMC_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

/* @EMMC_SPEED_MODE */
typedef enum {
    EMMC_MODE_NORMAL = 0, // Default speed (up to 25 MHz)
    EMMC_MODE_HIGH_SPEED, // High Speed (up to 50 MHz)
    EMMC_MODE_HS200, // HS200 (up to 200 MHz SDR)
    EMMC_MODE_HS400, // HS400 (up to 400 MHz DDR)
    EMMC_MODE_DDR50
} emmc_speed_mode_t;

/* @BUS_WIDTH */
typedef enum {
    EMMC_BUS_1BIT = 0, // 1-bit bus width
    EMMC_BUS_4BIT, // 4-bit bus width
    EMMC_BUS_8BIT, // 8-bit bus width
    EMMC_BUS_4BIT_DDR, // 4-bit bus width, dual data rate
    EMMC_BUS_8BIT_DDR // 8-bit bus width, dual data rate
} emmc_bus_width_t;

/* @TRANSFER_MODE */
typedef enum {
    EMMC_PIO,
    EMMC_SDMA,
    EMMC_ADMA,
} emmc_tranfer_mode;


#define AX_EMMC_MAX	1

struct ax_emmc_ctrl;
struct ax_emmc_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_emmc_driver {
	const char *name;
	const struct ax_emmc_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_emmc_desc {
	uint id;
	phys_addr_t base;
	phys_addr_t base2;				/* second block (PHY) */
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_emmc_driver *drv;
};

/* Runtime instance */
struct ax_emmc_ctrl {
	const struct ax_emmc_desc *desc;
	void __iomem *base;
	void __iomem *base2;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_EMMC_DESC(_id, _base, _base2, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_emmc_desc, emmc_##_id, ax_emmc_desc) = {	\
		.id = (_id), .base = (_base), .base2 = (_base2), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_emmc_ctrl *ax_emmc_get(uint id);	/* NULL: no controller/driver */
int ax_emmc_list(void);				/* print id -> driver map */

#define AX_EMMC_CALL(id, op, ...)					\
({								\
	struct ax_emmc_ctrl *__c = ax_emmc_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_emmc_ops {
    int (*probe)(struct ax_emmc_ctrl *c);	/* once, on first use; optional */

    /* Controller initialization */
    int (*init)(struct ax_emmc_ctrl *c);

    /* Controller reset */
    int (*reset)(struct ax_emmc_ctrl *c);

    /* Set transfer mode */
    int (*set_transfer)(struct ax_emmc_ctrl *c, emmc_tranfer_mode trans_mode);

    /* Set bus speed */
    int (*set_speed)(struct ax_emmc_ctrl *c, emmc_speed_mode_t speed_mode);

    /* Set bus width: 1, 4 or 8 bits */
    int (*set_bus_width)(struct ax_emmc_ctrl *c, emmc_bus_width_t bus_width);

    /* Read blocks from eMMC */
    int (*read)(struct ax_emmc_ctrl *c, uint32_t start, uint32_t blkcnt, void *dst);

    /* Write blocks to eMMC */
    int (*write)(struct ax_emmc_ctrl *c, uint32_t start, uint32_t blkcnt, const void *src);

    /* Erase blocks */
    int (*erase)(struct ax_emmc_ctrl *c, uint32_t start, uint32_t blkcnt);

    /* Get block size */
    uint32_t (*get_block_size)(struct ax_emmc_ctrl *c);

    /* Get total number of blocks */
    uint32_t (*get_block_count)(struct ax_emmc_ctrl *c);
};

/* One eMMC controller on the SoC */
#define AX_EMMC_ID	0

static inline int ax_emmc_init(void)
{ return AX_EMMC_CALL(AX_EMMC_ID, init); }

static inline int ax_emmc_reset(void)
{ return AX_EMMC_CALL(AX_EMMC_ID, reset); }

static inline int ax_emmc_set_transfer(emmc_tranfer_mode trans_mode)
{ return AX_EMMC_CALL(AX_EMMC_ID, set_transfer, trans_mode); }

static inline int ax_emmc_set_speed(emmc_speed_mode_t speed_mode)
{ return AX_EMMC_CALL(AX_EMMC_ID, set_speed, speed_mode); }

static inline int ax_emmc_set_bus_width(emmc_bus_width_t bus_width)
{ return AX_EMMC_CALL(AX_EMMC_ID, set_bus_width, bus_width); }

static inline int ax_emmc_read(uint32_t start, uint32_t blkcnt, void *dst)
{ return AX_EMMC_CALL(AX_EMMC_ID, read, start, blkcnt, dst); }

static inline int ax_emmc_write(uint32_t start, uint32_t blkcnt, const void *src)
{ return AX_EMMC_CALL(AX_EMMC_ID, write, start, blkcnt, src); }

static inline int ax_emmc_erase(uint32_t start, uint32_t blkcnt)
{ return AX_EMMC_CALL(AX_EMMC_ID, erase, start, blkcnt); }

/* 0 when there is no controller or the op is missing */
static inline uint32_t ax_emmc_get_block_size(void)
{
    struct ax_emmc_ctrl *c = ax_emmc_get(AX_EMMC_ID);

    if (!c || !c->desc->drv->ops->get_block_size)
        return 0;

    return c->desc->drv->ops->get_block_size(c);
}

static inline uint32_t ax_emmc_get_block_count(void)
{
    struct ax_emmc_ctrl *c = ax_emmc_get(AX_EMMC_ID);

    if (!c || !c->desc->drv->ops->get_block_count)
        return 0;

    return c->desc->drv->ops->get_block_count(c);
}

#endif /* __EMMC_H */

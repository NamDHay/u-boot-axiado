/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_WDT_H
#define __AX_WDT_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_WDT_MAX	4

struct ax_wdt_ctrl;
struct ax_wdt_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_wdt_driver {
	const char *name;
	const struct ax_wdt_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_wdt_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_wdt_driver *drv;
};

/* Runtime instance */
struct ax_wdt_ctrl {
	const struct ax_wdt_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_WDT_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_wdt_desc, wdt_##_id, ax_wdt_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_wdt_ctrl *ax_wdt_get(uint id);	/* NULL: no controller/driver */
int ax_wdt_list(void);				/* print id -> driver map */

#define AX_WDT_CALL(id, op, ...)					\
({								\
	struct ax_wdt_ctrl *__c = ax_wdt_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_wdt_ops {
	int (*probe)(struct ax_wdt_ctrl *c);		/* once, on first use; optional */
	int (*start)(struct ax_wdt_ctrl *c, u64 timeout);
	int (*stop)(struct ax_wdt_ctrl *c);
	int (*reset)(struct ax_wdt_ctrl *c);
	int (*expire_now)(struct ax_wdt_ctrl *c);
};

/* The watchdog of the calling core (its id is MPIDR_EL1.Aff0) */
uint ax_wdt_core_id(void);

static inline int ax_wdt_start(u64 timeout)
{ return AX_WDT_CALL(ax_wdt_core_id(), start, timeout); }
static inline int ax_wdt_stop(void)
{ return AX_WDT_CALL(ax_wdt_core_id(), stop); }
static inline int ax_wdt_reset(void)
{ return AX_WDT_CALL(ax_wdt_core_id(), reset); }
static inline int ax_wdt_expire_now(void)
{ return AX_WDT_CALL(ax_wdt_core_id(), expire_now); }

#endif /* __AX_WDT_H */

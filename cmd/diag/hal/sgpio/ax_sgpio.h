/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_SGPIO_H
#define __AX_SGPIO_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_SGPIO_MAX	3

struct ax_sgpio_ctrl;
struct ax_sgpio_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_sgpio_driver {
	const char *name;
	const struct ax_sgpio_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_sgpio_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_sgpio_driver *drv;
};

/* Runtime instance */
struct ax_sgpio_ctrl {
	const struct ax_sgpio_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_SGPIO_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_sgpio_desc, sgpio_##_id, ax_sgpio_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_sgpio_ctrl *ax_sgpio_get(uint id);	/* NULL: no controller/driver */
int ax_sgpio_list(void);				/* print id -> driver map */

#define AX_SGPIO_CALL(id, op, ...)					\
({								\
	struct ax_sgpio_ctrl *__c = ax_sgpio_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_sgpio_ops {
	int (*probe)(struct ax_sgpio_ctrl *c);		/* once, on first use; optional */
	/* speed_hz: shift clock, 0 = driver default */
	int (*request)(struct ax_sgpio_ctrl *c, u16 total_pin, u32 speed_hz);
	int (*set_value)(struct ax_sgpio_ctrl *c, const u32 *data_out_slice, size_t len);
	int (*get_value)(struct ax_sgpio_ctrl *c, u32 *data_in_slice, size_t len);
};

static inline int ax_sgpio_request(u8 bus, u16 total_pin, u32 speed_hz)
{ return AX_SGPIO_CALL(bus, request, total_pin, speed_hz); }
static inline int ax_sgpio_set_value(u8 bus, const u32 *data_out_slice, size_t len)
{ return AX_SGPIO_CALL(bus, set_value, data_out_slice, len); }
static inline int ax_sgpio_get_value(u8 bus, u32 *data_in_slice, size_t len)
{ return AX_SGPIO_CALL(bus, get_value, data_in_slice, len); }

#endif /* __AX_SGPIO_H */

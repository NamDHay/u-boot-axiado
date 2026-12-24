/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_GPIO_H
#define __AX_GPIO_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_GPIO_MAX	8

struct ax_gpio_ctrl;
struct ax_gpio_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_gpio_driver {
	const char *name;
	const struct ax_gpio_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_gpio_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_gpio_driver *drv;
};

/* Runtime instance */
struct ax_gpio_ctrl {
	const struct ax_gpio_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_GPIO_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_gpio_desc, gpio_##_id, ax_gpio_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_gpio_ctrl *ax_gpio_get(uint id);	/* NULL: no controller/driver */
int ax_gpio_list(void);				/* print id -> driver map */

#define AX_GPIO_CALL(id, op, ...)					\
({								\
	struct ax_gpio_ctrl *__c = ax_gpio_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

/* Controllers are banks of 32 pins; the HAL splits a global pin number */
#define AX_GPIO_PINS_PER_BANK	32

struct ax_gpio_ops {
	int (*probe)(struct ax_gpio_ctrl *c);		/* once, on first use; optional */
	int (*request)(struct ax_gpio_ctrl *c, unsigned pin, const char *label);
	int (*set_direction)(struct ax_gpio_ctrl *c, unsigned pin, unsigned dir);
	int (*set_value)(struct ax_gpio_ctrl *c, unsigned pin, unsigned value);
	int (*get_value)(struct ax_gpio_ctrl *c, unsigned pin);
	int (*free)(struct ax_gpio_ctrl *c, unsigned pin);
};

#define AX_GPIO_PIN_CALL(pin, op, ...)\
	AX_GPIO_CALL((pin) / AX_GPIO_PINS_PER_BANK, op,\
		     (pin) % AX_GPIO_PINS_PER_BANK, ##__VA_ARGS__)

static inline int ax_gpio_request(unsigned pin, const char *label)
{ return AX_GPIO_PIN_CALL(pin, request, label); }
static inline int ax_gpio_set_direction(unsigned pin, unsigned dir)
{ return AX_GPIO_PIN_CALL(pin, set_direction, dir); }
static inline int ax_gpio_set_value(unsigned pin, unsigned value)
{ return AX_GPIO_PIN_CALL(pin, set_value, value); }
static inline int ax_gpio_get_value(unsigned pin)
{ return AX_GPIO_PIN_CALL(pin, get_value); }
static inline int ax_gpio_free(unsigned pin)
{ return AX_GPIO_PIN_CALL(pin, free); }

#endif /* __AX_GPIO_H */

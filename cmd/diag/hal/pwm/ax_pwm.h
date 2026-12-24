/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_PWM_H
#define __AX_PWM_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_PWM_MAX	16

struct ax_pwm_ctrl;
struct ax_pwm_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_pwm_driver {
	const char *name;
	const struct ax_pwm_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_pwm_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_pwm_driver *drv;
};

/* Runtime instance */
struct ax_pwm_ctrl {
	const struct ax_pwm_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_PWM_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_pwm_desc, pwm_##_id, ax_pwm_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_pwm_ctrl *ax_pwm_get(uint id);	/* NULL: no controller/driver */
int ax_pwm_list(void);				/* print id -> driver map */

#define AX_PWM_CALL(id, op, ...)					\
({								\
	struct ax_pwm_ctrl *__c = ax_pwm_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_pwm_ops {
	int (*probe)(struct ax_pwm_ctrl *c);		/* once, on first use; optional */

	/*
	 * set_config() - Set the PWM period and duty period (ns). Returns 0 or
	 * -ve on error.
	 */
	int (*set_config)(struct ax_pwm_ctrl *c, uint period_ns, uint duty_ns);
	/* set_enable() - true to enable, false to disable */
	int (*set_enable)(struct ax_pwm_ctrl *c, bool enable);
	/* set_invert() - true to invert, false to keep normal polarity */
	int (*set_invert)(struct ax_pwm_ctrl *c, bool polarity);
};

/* Public API: @channel is the PWM instance id */
static inline int ax_pwm_set_config(uint channel, uint period_ns, uint duty_ns)
{ return AX_PWM_CALL(channel, set_config, period_ns, duty_ns); }
static inline int ax_pwm_set_enable(uint channel, bool enable)
{ return AX_PWM_CALL(channel, set_enable, enable); }
static inline int ax_pwm_set_invert(uint channel, bool polarity)
{ return AX_PWM_CALL(channel, set_invert, polarity); }

#endif /* __AX_PWM_H */

/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_RTC_H
#define __AX_RTC_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#include <rtc_def.h>

#define AX_RTC_MAX	1

struct ax_rtc_ctrl;
struct ax_rtc_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_rtc_driver {
	const char *name;
	const struct ax_rtc_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_rtc_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_rtc_driver *drv;
};

/* Runtime instance */
struct ax_rtc_ctrl {
	const struct ax_rtc_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_RTC_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_rtc_desc, rtc_##_id, ax_rtc_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_rtc_ctrl *ax_rtc_get_ctrl(uint id);	/* NULL: no controller/driver */
int ax_rtc_list(void);				/* print id -> driver map */

#define AX_RTC_CALL(id, op, ...)					\
({								\
	struct ax_rtc_ctrl *__c = ax_rtc_get_ctrl(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_rtc_ops {
	int (*probe)(struct ax_rtc_ctrl *c);		/* once, on first use; optional */
	int (*init)(struct ax_rtc_ctrl *c);
	int (*set)(struct ax_rtc_ctrl *c, const struct rtc_time *tm);
	int (*get)(struct ax_rtc_ctrl *c, struct rtc_time *tm);
};

/* One RTC on every SoC */
#define AX_RTC_ID	0

static inline int ax_rtc_init(void)
{ return AX_RTC_CALL(AX_RTC_ID, init); }
static inline int ax_rtc_set(const struct rtc_time *tm)
{ return AX_RTC_CALL(AX_RTC_ID, set, tm); }
static inline int ax_rtc_get(struct rtc_time *tm)
{ return AX_RTC_CALL(AX_RTC_ID, get, tm); }

#endif /* __AX_RTC_H */

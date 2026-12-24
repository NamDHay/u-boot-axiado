/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_HDMI_PHY_H
#define __AX_HDMI_PHY_H

#include "ax_hdmi_common.h"

/*
 * Layer 2: HDMI TX PHY (Innosilicon HDMI 1.4, inno_hdmi.c).
 * Serializes the parallel video from the display controller into TMDS.
 */


#define AX_HDMI_PHY_MAX	1

struct ax_hdmi_phy_ctrl;
struct ax_hdmi_phy_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_hdmi_phy_driver {
	const char *name;
	const struct ax_hdmi_phy_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_hdmi_phy_desc {
	uint id;
	phys_addr_t base;
	phys_addr_t base2;				/* second block (PHY) */
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_hdmi_phy_driver *drv;
};

/* Runtime instance */
struct ax_hdmi_phy_ctrl {
	const struct ax_hdmi_phy_desc *desc;
	void __iomem *base;
	void __iomem *base2;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_HDMI_PHY_DESC(_id, _base, _base2, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_hdmi_phy_desc, hdmi_phy_##_id, ax_hdmi_phy_desc) = {	\
		.id = (_id), .base = (_base), .base2 = (_base2), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_hdmi_phy_ctrl *ax_hdmi_phy_get(uint id);	/* NULL: no controller/driver */
int ax_hdmi_phy_list(void);				/* print id -> driver map */

#define AX_HDMI_PHY_CALL(id, op, ...)					\
({								\
	struct ax_hdmi_phy_ctrl *__c = ax_hdmi_phy_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_hdmi_phy_ops {
    int (*probe)(struct ax_hdmi_phy_ctrl *c);   /* once, on first use; optional */
    int (*reset)(struct ax_hdmi_phy_ctrl *c);
    int (*init)(struct ax_hdmi_phy_ctrl *c);
    int (*deinit)(struct ax_hdmi_phy_ctrl *c);

    int (*power_on)(struct ax_hdmi_phy_ctrl *c);
    int (*power_off)(struct ax_hdmi_phy_ctrl *c);

    /* Programs the PLLs from mode->pixel_clock and mode->depth */
    int (*set_mode)(struct ax_hdmi_phy_ctrl *c, const struct ax_hdmi_mode *mode);

    int (*bist)(struct ax_hdmi_phy_ctrl *c);
};

/* One HDMI TX PHY on the SoC */
#define AX_HDMI_PHY_ID 0

static inline int ax_hdmi_phy_reset(void)
{ return AX_HDMI_PHY_CALL(AX_HDMI_PHY_ID, reset); }

static inline int ax_hdmi_phy_init(void)
{ return AX_HDMI_PHY_CALL(AX_HDMI_PHY_ID, init); }

static inline int ax_hdmi_phy_deinit(void)
{ return AX_HDMI_PHY_CALL(AX_HDMI_PHY_ID, deinit); }

static inline int ax_hdmi_phy_power_on(void)
{ return AX_HDMI_PHY_CALL(AX_HDMI_PHY_ID, power_on); }

static inline int ax_hdmi_phy_power_off(void)
{ return AX_HDMI_PHY_CALL(AX_HDMI_PHY_ID, power_off); }

static inline int ax_hdmi_phy_set_mode(const struct ax_hdmi_mode *mode)
{ return AX_HDMI_PHY_CALL(AX_HDMI_PHY_ID, set_mode, mode); }

static inline int ax_hdmi_phy_bist(void)
{ return AX_HDMI_PHY_CALL(AX_HDMI_PHY_ID, bist); }

#endif /* __AX_HDMI_PHY_H */

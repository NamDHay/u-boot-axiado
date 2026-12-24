/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_HDMI_BRIDGE_H
#define __AX_HDMI_BRIDGE_H

#include "ax_hdmi_common.h"

/*
 * Layer 3: optional display bridge between the PHY and the connector
 * (for example an ANX7688 or another HDMI-to-DP switch). Boards without a
 * bridge leave the ops empty, and the glue layer skips it.
 */

/* get_status() bits */
#define AX_BRIDGE_STATUS_HPD        BIT(0)  /* sink hot-plug detected */
#define AX_BRIDGE_STATUS_LINK_UP    BIT(1)  /* output link trained */
#define AX_BRIDGE_STATUS_ENABLED    BIT(2)

#define AX_BRIDGE_EDID_BLOCK_SIZE   128

/* struct ax_hdmi_bridge_priv pin value for an optional pin that is not wired */
#define AX_BRIDGE_PIN_NONE          0xff

enum ax_hdmi_bridge_bus_type {
    AX_BRIDGE_BUS_I2C,
    AX_BRIDGE_BUS_I3C,
};

/**
 * struct ax_hdmi_bridge_priv - uclass information for video bridges
 *
 * @sleep_pin:	GPIO to assert to power down the bridge
 * @reset_pin:	GPIO to assert to reset the bridge
 * @hotplug_pin:	Optional GPIO to check if bridge is connected
 *		(AX_BRIDGE_PIN_NONE when not wired)
 */
struct ax_hdmi_bridge_priv {
    u8 sleep_pin;
    u8 reset_pin;
    u8 hotplug_pin;
};

/* How the bridge is reached on its control bus */
struct ax_hdmi_bridge_dev {
    struct ax_i2c_client *client;
    u8 edid_addr;
    void *priv;
};


#define AX_HDMI_BRIDGE_MAX	1

struct ax_hdmi_bridge_ctrl;
struct ax_hdmi_bridge_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_hdmi_bridge_driver {
	const char *name;
	const struct ax_hdmi_bridge_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_hdmi_bridge_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_hdmi_bridge_driver *drv;
};

/* Runtime instance */
struct ax_hdmi_bridge_ctrl {
	const struct ax_hdmi_bridge_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_HDMI_BRIDGE_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_hdmi_bridge_desc, hdmi_bridge_##_id, ax_hdmi_bridge_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_hdmi_bridge_ctrl *ax_hdmi_bridge_get(uint id);	/* NULL: no controller/driver */
int ax_hdmi_bridge_list(void);				/* print id -> driver map */

#define AX_HDMI_BRIDGE_CALL(id, op, ...)					\
({								\
	struct ax_hdmi_bridge_ctrl *__c = ax_hdmi_bridge_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_hdmi_bridge_ops {
    int (*probe)(struct ax_hdmi_bridge_ctrl *c);    /* once, on first use; optional */
    int (*reset)(struct ax_hdmi_bridge_ctrl *c);
    int (*init)(struct ax_hdmi_bridge_ctrl *c, const struct ax_hdmi_bridge_dev *dev);
    int (*deinit)(struct ax_hdmi_bridge_ctrl *c);

    int (*enable)(struct ax_hdmi_bridge_ctrl *c);
    int (*disable)(struct ax_hdmi_bridge_ctrl *c);

    int (*get_hpd)(struct ax_hdmi_bridge_ctrl *c, bool *connected);
    int (*get_status)(struct ax_hdmi_bridge_ctrl *c, u32 *status);  /* AX_BRIDGE_STATUS_* */

    /* Reads size bytes (multiple of 128) of the sink EDID into buf */
    int (*read_edid)(struct ax_hdmi_bridge_ctrl *c, u8 *buf, u32 size);
};

/* One display bridge slot on the board; no desc in the map = no bridge */
#define AX_HDMI_BRIDGE_ID 0

static inline int ax_hdmi_bridge_reset(void)
{ return AX_HDMI_BRIDGE_CALL(AX_HDMI_BRIDGE_ID, reset); }

static inline int ax_hdmi_bridge_init(const struct ax_hdmi_bridge_dev *dev)
{ return AX_HDMI_BRIDGE_CALL(AX_HDMI_BRIDGE_ID, init, dev); }

static inline int ax_hdmi_bridge_enable(void)
{ return AX_HDMI_BRIDGE_CALL(AX_HDMI_BRIDGE_ID, enable); }

static inline int ax_hdmi_bridge_disable(void)
{ return AX_HDMI_BRIDGE_CALL(AX_HDMI_BRIDGE_ID, disable); }

static inline int ax_hdmi_bridge_get_hpd(bool *connected)
{ return AX_HDMI_BRIDGE_CALL(AX_HDMI_BRIDGE_ID, get_hpd, connected); }

static inline int ax_hdmi_bridge_get_status(u32 *status)
{ return AX_HDMI_BRIDGE_CALL(AX_HDMI_BRIDGE_ID, get_status, status); }

static inline int ax_hdmi_bridge_read_edid(u8 *buf, u32 size)
{ return AX_HDMI_BRIDGE_CALL(AX_HDMI_BRIDGE_ID, read_edid, buf, size); }

#endif /* __AX_HDMI_BRIDGE_H */

/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * HDMI pipeline layer 3: display bridge ops
 *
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

struct ax_hdmi_bridge_ops {
    int (*reset)(void);
    int (*init)(const struct ax_hdmi_bridge_dev *dev);
    int (*deinit)(void);

    int (*enable)(void);
    int (*disable)(void);

    int (*get_hpd)(bool *connected);
    int (*get_status)(u32 *status);     /* AX_BRIDGE_STATUS_* */

    /* Reads size bytes (multiple of 128) of the sink EDID into buf */
    int (*read_edid)(u8 *buf, u32 size);
};

extern struct ax_hdmi_bridge_ops hdmi_bridge;

static inline int ax_hdmi_bridge_reset(void)
{
    return AX_HDMI_CALL(hdmi_bridge, reset);
}

static inline int ax_hdmi_bridge_init(const struct ax_hdmi_bridge_dev *dev)
{
    return AX_HDMI_CALL(hdmi_bridge, init, dev);
}

static inline int ax_hdmi_bridge_enable(void)
{
    return AX_HDMI_CALL(hdmi_bridge, enable);
}

static inline int ax_hdmi_bridge_disable(void)
{
    return AX_HDMI_CALL(hdmi_bridge, disable);
}

static inline int ax_hdmi_bridge_get_hpd(bool *connected)
{
    return AX_HDMI_CALL(hdmi_bridge, get_hpd, connected);
}

static inline int ax_hdmi_bridge_get_status(u32 *status)
{
    return AX_HDMI_CALL(hdmi_bridge, get_status, status);
}

static inline int ax_hdmi_bridge_read_edid(u8 *buf, u32 size)
{
    return AX_HDMI_CALL(hdmi_bridge, read_edid, buf, size);
}

#endif /* __AX_HDMI_BRIDGE_H */

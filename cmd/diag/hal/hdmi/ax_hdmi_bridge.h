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

struct ax_hdmi_bridge_ops {
    int (*reset)(void);
    int (*init)(void);
    int (*deinit)(void);

    int (*enable)(void);
    int (*disable)(void);

    int (*get_chip_id)(u32 *id);        /* identity check over I2C */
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

static inline int ax_hdmi_bridge_init(void)
{
    return AX_HDMI_CALL(hdmi_bridge, init);
}

static inline int ax_hdmi_bridge_deinit(void)
{
    return AX_HDMI_CALL(hdmi_bridge, deinit);
}

static inline int ax_hdmi_bridge_enable(void)
{
    return AX_HDMI_CALL(hdmi_bridge, enable);
}

static inline int ax_hdmi_bridge_disable(void)
{
    return AX_HDMI_CALL(hdmi_bridge, disable);
}

static inline int ax_hdmi_bridge_get_chip_id(u32 *id)
{
    return AX_HDMI_CALL(hdmi_bridge, get_chip_id, id);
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

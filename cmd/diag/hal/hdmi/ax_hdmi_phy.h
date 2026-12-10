/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * HDMI pipeline layer 2: HDMI PHY ops
 *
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

struct ax_hdmi_phy_ops {
    int (*reset)(void);
    int (*init)(void);
    int (*deinit)(void);

    int (*power_on)(void);
    int (*power_off)(void);

    /* Programs the PLLs from mode->pixel_clock and mode->depth */
    int (*set_mode)(const struct ax_hdmi_mode *mode);

    int (*bist)(void);
};

extern struct ax_hdmi_phy_ops hdmi_phy;

static inline int ax_hdmi_phy_reset(void)
{
    return AX_HDMI_CALL(hdmi_phy, reset);
}

static inline int ax_hdmi_phy_init(void)
{
    return AX_HDMI_CALL(hdmi_phy, init);
}

static inline int ax_hdmi_phy_deinit(void)
{
    return AX_HDMI_CALL(hdmi_phy, deinit);
}

static inline int ax_hdmi_phy_power_on(void)
{
    return AX_HDMI_CALL(hdmi_phy, power_on);
}

static inline int ax_hdmi_phy_power_off(void)
{
    return AX_HDMI_CALL(hdmi_phy, power_off);
}

static inline int ax_hdmi_phy_set_mode(const struct ax_hdmi_mode *mode)
{
    return AX_HDMI_CALL(hdmi_phy, set_mode, mode);
}

static inline int ax_hdmi_phy_bist(void)
{
    return AX_HDMI_CALL(hdmi_phy, bist);
}

#endif /* __AX_HDMI_PHY_H */

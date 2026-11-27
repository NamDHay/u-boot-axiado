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

    /* Optional signal-integrity tuning */
    int (*set_swing)(u32 swing);
    int (*set_pre_emphasis)(u32 level);
    int (*set_termination)(u32 value);
    int (*calibrate)(void);

    int (*get_lock)(bool *locked);          /* pre- and post-PLL locked */
    int (*get_rx_sense)(bool *detected);    /* sink termination detected */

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

static inline int ax_hdmi_phy_set_swing(u32 swing)
{
    return AX_HDMI_CALL(hdmi_phy, set_swing, swing);
}

static inline int ax_hdmi_phy_set_pre_emphasis(u32 level)
{
    return AX_HDMI_CALL(hdmi_phy, set_pre_emphasis, level);
}

static inline int ax_hdmi_phy_set_termination(u32 value)
{
    return AX_HDMI_CALL(hdmi_phy, set_termination, value);
}

static inline int ax_hdmi_phy_calibrate(void)
{
    return AX_HDMI_CALL(hdmi_phy, calibrate);
}

static inline int ax_hdmi_phy_get_lock(bool *locked)
{
    return AX_HDMI_CALL(hdmi_phy, get_lock, locked);
}

static inline int ax_hdmi_phy_get_rx_sense(bool *detected)
{
    return AX_HDMI_CALL(hdmi_phy, get_rx_sense, detected);
}

static inline int ax_hdmi_phy_bist(void)
{
    return AX_HDMI_CALL(hdmi_phy, bist);
}

#endif /* __AX_HDMI_PHY_H */

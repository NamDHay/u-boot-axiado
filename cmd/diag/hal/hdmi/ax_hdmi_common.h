/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * HDMI pipeline: common definitions
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_HDMI_COMMON_H
#define __AX_HDMI_COMMON_H

#include <linux/bitops.h>
#include <linux/errno.h>
#include <linux/types.h>

/*
 * Types shared by the three HDMI pipeline layers:
 *
 *   display controller (ax_hdmi_lcdc.h)  pixels from DRAM -> parallel video
 *   HDMI PHY           (ax_hdmi_phy.h)   parallel video   -> TMDS
 *   display bridge     (ax_hdmi_bridge.h) optional external chip (e.g. ANX7688)
 */

enum ax_hdmi_color_format {
    AX_HDMI_RGB,
    AX_HDMI_YUV444,
    AX_HDMI_YUV422,
};

enum ax_hdmi_color_depth {
    AX_HDMI_BPC_8  = 8,
    AX_HDMI_BPC_10 = 10,
    AX_HDMI_BPC_12 = 12,
};

/* ax_hdmi_mode.flags */
#define AX_HDMI_FLAG_HSYNC_LOW  BIT(0)  /* active-low HSYNC */
#define AX_HDMI_FLAG_VSYNC_LOW  BIT(1)  /* active-low VSYNC */
#define AX_HDMI_FLAG_DE_LOW     BIT(2)  /* active-low data enable */
#define AX_HDMI_FLAG_PCLK_FALL  BIT(3)  /* pixel data on falling edge */
#define AX_HDMI_FLAG_INTERLACED BIT(4)

struct ax_hdmi_mode {
    u32 width;          /* active pixels */
    u32 height;         /* active lines */
    u32 refresh;        /* Hz */
    u32 pixel_clock;    /* kHz */

    u32 h_front_porch;
    u32 h_sync;
    u32 h_back_porch;

    u32 v_front_porch;
    u32 v_sync;
    u32 v_back_porch;

    u32 flags;          /* AX_HDMI_FLAG_* */

    enum ax_hdmi_color_format format;
    enum ax_hdmi_color_depth depth;
};

/*
 * Call an op of an ops structure; -ENOSYS when the layer has no driver
 * or the driver does not implement that op.
 */
#define AX_HDMI_CALL(_ops, _func, ...)                  \
    ({                                                  \
        int __ret;                                      \
        if ((_ops)._func == NULL)                       \
            __ret = -ENOSYS;                            \
        else                                            \
            __ret = (_ops)._func(__VA_ARGS__);          \
        __ret;                                          \
    })

#endif /* __AX_HDMI_COMMON_H */

/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * HDMI pipeline layer 1: display controller ops
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_HDMI_LCDC_H
#define __AX_HDMI_LCDC_H

#include "ax_hdmi_common.h"

/*
 * Layer 1: display controller (Digital Blocks DB9000, db9000_lcdc.c).
 * Reads the framebuffer from DRAM and generates the parallel video timing.
 */

struct ax_hdmi_framebuffer {
    ulong base;     /* physical address */
    u32 size;       /* bytes */
    u32 stride;     /* bytes per line */
    u32 width;
    u32 height;
};

/* get_status() bits */
#define AX_LCDC_STATUS_ENABLED  BIT(0)
#define AX_LCDC_STATUS_VSYNC    BIT(1)
#define AX_LCDC_STATUS_UNDERRUN BIT(2)  /* FIFO underrun seen */
#define AX_LCDC_STATUS_BUS_ERR  BIT(3)  /* AXI error seen */

/* test_pattern() */
enum ax_lcdc_pattern {
    AX_LCDC_PATTERN_OFF,        /* show the framebuffer */
    AX_LCDC_PATTERN_COLOR_BAR,
    AX_LCDC_PATTERN_RAMP,
    AX_LCDC_PATTERN_SOLID,
};

struct ax_hdmi_lcdc_ops {
    int (*reset)(void);
    int (*init)(void);
    int (*deinit)(void);

    /* Timing, pixel clock, color format and depth come from the mode */
    int (*set_mode)(const struct ax_hdmi_mode *mode);
    int (*set_framebuffer)(const struct ax_hdmi_framebuffer *fb);

    int (*enable)(void);
    int (*disable)(void);

    int (*get_status)(u32 *status);         /* AX_LCDC_STATUS_* */
    int (*get_frame_count)(u32 *count);

    /* Built-in pattern generator: lets a diag run without a framebuffer */
    int (*test_pattern)(enum ax_lcdc_pattern pattern);
};

extern struct ax_hdmi_lcdc_ops hdmi_lcdc;

static inline int ax_hdmi_lcdc_reset(void)
{
    return AX_HDMI_CALL(hdmi_lcdc, reset);
}

static inline int ax_hdmi_lcdc_init(void)
{
    return AX_HDMI_CALL(hdmi_lcdc, init);
}

static inline int ax_hdmi_lcdc_deinit(void)
{
    return AX_HDMI_CALL(hdmi_lcdc, deinit);
}

static inline int ax_hdmi_lcdc_set_mode(const struct ax_hdmi_mode *mode)
{
    return AX_HDMI_CALL(hdmi_lcdc, set_mode, mode);
}

static inline int ax_hdmi_lcdc_set_framebuffer(
    const struct ax_hdmi_framebuffer *fb)
{
    return AX_HDMI_CALL(hdmi_lcdc, set_framebuffer, fb);
}

static inline int ax_hdmi_lcdc_enable(void)
{
    return AX_HDMI_CALL(hdmi_lcdc, enable);
}

static inline int ax_hdmi_lcdc_disable(void)
{
    return AX_HDMI_CALL(hdmi_lcdc, disable);
}

static inline int ax_hdmi_lcdc_get_status(u32 *status)
{
    return AX_HDMI_CALL(hdmi_lcdc, get_status, status);
}

static inline int ax_hdmi_lcdc_get_frame_count(u32 *count)
{
    return AX_HDMI_CALL(hdmi_lcdc, get_frame_count, count);
}

static inline int ax_hdmi_lcdc_test_pattern(enum ax_lcdc_pattern pattern)
{
    return AX_HDMI_CALL(hdmi_lcdc, test_pattern, pattern);
}

#endif /* __AX_HDMI_LCDC_H */

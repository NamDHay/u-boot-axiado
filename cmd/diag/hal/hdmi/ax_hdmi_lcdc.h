/* SPDX-License-Identifier: GPL-2.0+ */
/*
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


#define AX_HDMI_LCDC_MAX	1

struct ax_hdmi_lcdc_ctrl;
struct ax_hdmi_lcdc_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_hdmi_lcdc_driver {
	const char *name;
	const struct ax_hdmi_lcdc_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_hdmi_lcdc_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_hdmi_lcdc_driver *drv;
};

/* Runtime instance */
struct ax_hdmi_lcdc_ctrl {
	const struct ax_hdmi_lcdc_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_HDMI_LCDC_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_hdmi_lcdc_desc, hdmi_lcdc_##_id, ax_hdmi_lcdc_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_hdmi_lcdc_ctrl *ax_hdmi_lcdc_get(uint id);	/* NULL: no controller/driver */
int ax_hdmi_lcdc_list(void);				/* print id -> driver map */

#define AX_HDMI_LCDC_CALL(id, op, ...)					\
({								\
	struct ax_hdmi_lcdc_ctrl *__c = ax_hdmi_lcdc_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_hdmi_lcdc_ops {
    int (*probe)(struct ax_hdmi_lcdc_ctrl *c);  /* once, on first use; optional */
    int (*reset)(struct ax_hdmi_lcdc_ctrl *c);
    int (*init)(struct ax_hdmi_lcdc_ctrl *c);
    int (*deinit)(struct ax_hdmi_lcdc_ctrl *c);

    /* Timing, pixel clock, color format and depth come from the mode */
    int (*set_mode)(struct ax_hdmi_lcdc_ctrl *c, const struct ax_hdmi_mode *mode);
    int (*set_framebuffer)(struct ax_hdmi_lcdc_ctrl *c,
                           const struct ax_hdmi_framebuffer *fb);

    int (*enable)(struct ax_hdmi_lcdc_ctrl *c);
    int (*disable)(struct ax_hdmi_lcdc_ctrl *c);

    int (*get_status)(struct ax_hdmi_lcdc_ctrl *c, u32 *status);    /* AX_LCDC_STATUS_* */
    int (*get_frame_count)(struct ax_hdmi_lcdc_ctrl *c, u32 *count);

    /* Built-in pattern generator: lets a diag run without a framebuffer */
    int (*test_pattern)(struct ax_hdmi_lcdc_ctrl *c, enum ax_lcdc_pattern pattern);
};

/* One display controller on the SoC */
#define AX_HDMI_LCDC_ID 0

static inline int ax_hdmi_lcdc_reset(void)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, reset); }

static inline int ax_hdmi_lcdc_init(void)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, init); }

static inline int ax_hdmi_lcdc_deinit(void)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, deinit); }

static inline int ax_hdmi_lcdc_set_mode(const struct ax_hdmi_mode *mode)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, set_mode, mode); }

static inline int ax_hdmi_lcdc_set_framebuffer(const struct ax_hdmi_framebuffer *fb)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, set_framebuffer, fb); }

static inline int ax_hdmi_lcdc_enable(void)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, enable); }

static inline int ax_hdmi_lcdc_disable(void)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, disable); }

static inline int ax_hdmi_lcdc_get_status(u32 *status)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, get_status, status); }

static inline int ax_hdmi_lcdc_get_frame_count(u32 *count)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, get_frame_count, count); }

static inline int ax_hdmi_lcdc_test_pattern(enum ax_lcdc_pattern pattern)
{ return AX_HDMI_LCDC_CALL(AX_HDMI_LCDC_ID, test_pattern, pattern); }

#endif /* __AX_HDMI_LCDC_H */

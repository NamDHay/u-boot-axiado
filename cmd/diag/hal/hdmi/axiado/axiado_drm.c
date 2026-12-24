// SPDX-License-Identifier: GPL-2.0+
/*
 * Axiado DRM Driver
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Glue over the three HDMI pipeline layers (ax_hdmi.h):
 *   display controller (ax_hdmi_lcdc.h), HDMI PHY (ax_hdmi_phy.h) and the
 *   optional display bridge (ax_hdmi_bridge.h).
 *
 * The bridge is detected at run time by ax_hdmi_bridge_init(). A board
 * without a bridge (no driver, or no chip answering) runs the plain
 * HDMI path.
 */

#include <dm.h>
#include <stdio.h>
#include <linux/errno.h>
#include <linux/iopoll.h>
#include <linux/types.h>

#include "ax_i2c.h"
#include "ax_hdmi.h"

/* ---- Board data: how the display bridge is wired --------------------- */
#ifdef CONFIG_AXIADO_AX3005
#define AXIADO_DRM_BRIDGE_BUS_TYPE  AX_CLIENT_BUS_I2C
#define AXIADO_DRM_BRIDGE_BUS       16      /* AX3000_CSR_BASE_ADRS_I2C */
#define AXIADO_DRM_BRIDGE_SPEED_HZ  100000
#elif CONFIG_AXIADO_AX3000
#define AXIADO_DRM_BRIDGE_BUS_TYPE  AX_CLIENT_BUS_I3C
#define AXIADO_DRM_BRIDGE_BUS       7      /* AX3000_CSR_BASE_ADRS_I2C */
#define AXIADO_DRM_BRIDGE_SPEED_HZ  100000
#endif

/*
 * Bridge GPIO numbers (ax_gpio pin numbers) from the board schematic.
 * POWER_EN and RESET_N are needed: while one is AX_BRIDGE_PIN_NONE the
 * bridge is not probed. HDMI_HPD is optional: with AX_BRIDGE_PIN_NONE the
 * bridge driver reads the hot-plug state from the chip.
 */
#ifdef CONFIG_AXIADO_AX3005
#define AXIADO_DRM_BRIDGE_SLEEP_PIN     56   /* POWER_EN */
#define AXIADO_DRM_BRIDGE_RESET_PIN     215    /* RESET_N */
#define AXIADO_DRM_BRIDGE_HOTPLUG_PIN   154    /* HDMI_HPD */
#elif CONFIG_AXIADO_AX3000
#define AXIADO_DRM_BRIDGE_SLEEP_PIN     39   /* POWER_EN */
#define AXIADO_DRM_BRIDGE_RESET_PIN     41    /* RESET_N */
#define AXIADO_DRM_BRIDGE_HOTPLUG_PIN   AX_BRIDGE_PIN_NONE    /* HDMI_HPD */
#endif

/* ---- Timing (ms / us) ------------------------------------------------ */
#define AXIADO_DRM_LINK_TIMEOUT_MS  3000    /* bridge output link trained */
#define AXIADO_DRM_LINK_POLL_US     10000

static struct ax_i2c_client axiado_drm_bridge_client = {
    .type = AXIADO_DRM_BRIDGE_BUS_TYPE,
    .bus = AXIADO_DRM_BRIDGE_BUS,
    .speed_hz = AXIADO_DRM_BRIDGE_SPEED_HZ,
};

static struct ax_hdmi_bridge_priv axiado_drm_bridge_pins;

static const struct ax_hdmi_bridge_dev axiado_drm_bridge_dev = {
    .client = &axiado_drm_bridge_client,
    .priv = &axiado_drm_bridge_pins,
};

/* True after a bridge answered ax_hdmi_bridge_init() */
static bool axiado_drm_bridge_present;

/*
 * Look for the display bridge on its control bus. This powers the chip up
 * and brings its firmware up, so a bridge that is found is also freshly
 * reset. Returns 0 when a bridge is there, -ENODEV when not.
 */
static int axiado_drm_bridge_detect(void)
{
    int ret;

    axiado_drm_bridge_present = false;

    if (!ax_hdmi_bridge_get(AX_HDMI_BRIDGE_ID))
        return -ENODEV;     /* no bridge driver in this build */

    if (AXIADO_DRM_BRIDGE_SLEEP_PIN == AX_BRIDGE_PIN_NONE ||
        AXIADO_DRM_BRIDGE_RESET_PIN == AX_BRIDGE_PIN_NONE) {
        printf("HDMI: bridge power/reset pins not set in axiado_drm.c, bridge skipped\n");
        return -ENODEV;
    }

    axiado_drm_bridge_pins.sleep_pin = AXIADO_DRM_BRIDGE_SLEEP_PIN;
    axiado_drm_bridge_pins.reset_pin = AXIADO_DRM_BRIDGE_RESET_PIN;
    axiado_drm_bridge_pins.hotplug_pin = AXIADO_DRM_BRIDGE_HOTPLUG_PIN;

    ret = ax_hdmi_bridge_init(&axiado_drm_bridge_dev);
    if (ret) {
        printf("HDMI: no display bridge detected (%d)\n", ret);
        return -ENODEV;
    }

    printf("HDMI: display bridge detected\n");
    axiado_drm_bridge_present = true;

    return 0;
}

/* Bridge status bits (AX_BRIDGE_STATUS_*), or a negative error */
static int axiado_drm_bridge_status_op(void)
{
    u32 status;
    int ret;

    ret = ax_hdmi_bridge_get_status(&status);

    return ret ? ret : (int)status;
}

/* After the PHY drives video: the bridge must train its output link */
static int axiado_drm_bridge_check_link(void)
{
    int ret, st;

    ret = read_poll_timeout(axiado_drm_bridge_status_op, st,
                            st < 0 || (st & AX_BRIDGE_STATUS_LINK_UP),
                            AXIADO_DRM_LINK_POLL_US,
                            AXIADO_DRM_LINK_TIMEOUT_MS * 1000);
    if (st < 0) {
        printf("HDMI: bridge status read failed (%d)\n", st);
        return st;
    }

    printf("HDMI: bridge hot-plug %s, link %s, output %s\n",
           st & AX_BRIDGE_STATUS_HPD ? "detected" : "not detected",
           st & AX_BRIDGE_STATUS_LINK_UP ? "up" : "down",
           st & AX_BRIDGE_STATUS_ENABLED ? "enabled" : "disabled");

    return ret;
}

/* Run a layer op; a layer without a driver or without the op is skipped */
static int axiado_drm_run(int (*op)(void), const char *name, int *ran)
{
    int ret = op();

    if (ret == -ENOSYS)
        return 0;
    if (ret)
        printf("HDMI: %s failed (%d)\n", name, ret);
    else
        (*ran)++;

    return ret;
}

/*
 * Reset the HDMI PHY, the display controller and the display bridge.
 * A bridge that is not there is not an error. Returns -ENOSYS only when no
 * layer has a reset.
 */
int ax_hdmi_reset(void)
{
    int ret, ran = 0;

    ret = axiado_drm_run(ax_hdmi_phy_reset, "PHY reset", &ran);
    if (ret)
        return ret;

    ret = axiado_drm_run(ax_hdmi_lcdc_reset, "display controller reset",
                         &ran);
    if (ret)
        return ret;

    if (axiado_drm_bridge_present) {
        ret = axiado_drm_run(ax_hdmi_bridge_reset, "bridge reset", &ran);
        if (ret) {
            axiado_drm_bridge_present = false;
            return ret;
        }
    } else if (!axiado_drm_bridge_detect()) {
        /* Detection power-cycles the bridge, which is its reset */
        ran++;
    }

    return ran ? 0 : -ENOSYS;
}

/*
 * HDMI BIST. Looks for the display bridge first:
 *   - bridge found: enable its output, run the PHY BIST through it, then
 *     check that the bridge trained its output link;
 *   - no bridge: run the PHY BIST alone.
 */
int ax_hdmi_bist(void)
{
    bool bridge = !axiado_drm_bridge_detect();
    int ret;

    if (bridge) {
        ret = ax_hdmi_bridge_enable();
        if (ret) {
            printf("HDMI: bridge enable failed (%d)\n", ret);
            return ret;
        }
    }

    /* Only the PHY has a BIST */
    ret = ax_hdmi_phy_bist();
    if (ret || !bridge)
        return ret;

    return axiado_drm_bridge_check_link();
}

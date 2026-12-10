// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>

#include "ax_hdmi.h"

/* Run one op of each layer; -ENOSYS (no driver / op) is not an error */
static int ax_hdmi_run(int (*lcdc_op)(void), int (*phy_op)(void),
                       int (*bridge_op)(void))
{
    int (*ops[])(void) = { phy_op, lcdc_op, bridge_op };
    int ret, i, ran = 0;

    for (i = 0; i < ARRAY_SIZE(ops); i++) {
        if (!ops[i])
            continue;
        ret = ops[i]();
        if (ret == -ENOSYS)
            continue;
        if (ret)
            return ret;
        ran++;
    }

    return ran ? 0 : -ENOSYS;
}

/* int ax_hdmi_reset(void) */
/* { */
/*     return ax_hdmi_run(ax_hdmi_lcdc_reset, ax_hdmi_phy_reset, */
/*                        ax_hdmi_bridge_reset); */
/* } */

/* int ax_hdmi_bist(void) */
/* { */
/*     /1* Only the PHY has a BIST *1/ */
/*     return ax_hdmi_run(NULL, ax_hdmi_phy_bist, NULL); */
/* } */

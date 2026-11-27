// SPDX-License-Identifier: GPL-2.0+
/*
 * HDMI display controller: weak ops
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include "ax_hdmi_lcdc.h"

/* Weak: the build links with no driver selected; a driver overrides it */
__weak struct ax_hdmi_lcdc_ops hdmi_lcdc;

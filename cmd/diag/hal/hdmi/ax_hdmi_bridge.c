// SPDX-License-Identifier: GPL-2.0+
/*
 * HDMI display bridge: weak ops
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include "ax_hdmi_bridge.h"

/* Weak: the build links with no driver selected; a driver overrides it */
__weak struct ax_hdmi_bridge_ops hdmi_bridge;

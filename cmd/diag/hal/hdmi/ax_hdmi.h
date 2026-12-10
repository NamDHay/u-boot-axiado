/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Axiado HDMI diagnostics: glue over the display pipeline
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_HDMI_H
#define __AX_HDMI_H

#include "ax_hdmi_common.h"
#include "ax_hdmi_lcdc.h"
#include "ax_hdmi_phy.h"
#include "ax_hdmi_bridge.h"

/*
 * Glue over the three layers (display controller, PHY, bridge). A layer
 * with no driver, or an op it does not implement, is skipped. The call
 * returns -ENOSYS only when every layer skipped it.
 */
int ax_hdmi_reset(void);
int ax_hdmi_bist(void);

#endif /* __AX_HDMI_H */

// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra HDMI bridge instance (data only). ANX7688 on the control bus: no registers of its own, so base is 0. The bus and pins are board data in axiado_drm.c.
 */

#include "ax_diag.h"
#include "ax_hdmi_bridge.h"
#include "anx7688.h"

AX_HDMI_BRIDGE_DESC(0, 0, 0, NULL, 0, &anx7688_driver);

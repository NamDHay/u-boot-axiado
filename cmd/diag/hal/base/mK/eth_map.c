// SPDX-License-Identifier: GPL-2.0+
/*
 * mK Ethernet ports (data only). No HCP Ethernet on mK: ax_eth_bind() returns -ENODEV
 * id = MAC index: 0 = XGMII, 1..4 = SGMII (RMII runs on the same MAC indexes at 100M).
 */

#include "ax_diag.h"
#include "ax_net.h"



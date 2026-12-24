// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra Ethernet controller (data only): one HCP block that owns the 5 ports; the driver derives MAC/PHY registers from the port. IRQ not recorded: irq left 0
 * port = MAC index: 0 = XGMII, 1..4 = SGMII (RMII runs on the same MAC indexes at 100M).
 */

#include "ax_diag.h"
#include "ax_net.h"
#include "axiado_hcp.h"

AX_ETH_DESC(0, AX3000_CSR_BASE_ADRS_HCP, AX3000_CSR_BASE_ADRS_ETH_PHY, 0, NULL, 0, 5, &axiado_hcp_driver);

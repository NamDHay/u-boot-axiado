// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra HDMI phy instance (data only). base = HDMI TX (DSUB + 0x1000), base2 = DSUB local control (DSUB + 0x1C00). IRQ: A53 GIC sheet, hdmi_int (151)
 */

#include "ax_diag.h"
#include "ax_hdmi_phy.h"
#include "inno_hdmi.h"

AX_HDMI_PHY_DESC(0, AX3000_CSR_BASE_ADRS_DSUB + 0x1000, AX3000_CSR_BASE_ADRS_DSUB + 0x1C00, 151, NULL, 0, &inno_hdmi_driver);

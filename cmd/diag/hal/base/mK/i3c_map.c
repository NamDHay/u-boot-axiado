// SPDX-License-Identifier: GPL-2.0+
/*
 * mK I3C instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_i3c.h"
#include "cdns_i3c.h"

AX_I3C_DESC(0, AX3000_CSR_BASE_ADRS_I3C0, 0, "I3C0", 200000000, &cdns_i3c_driver);
AX_I3C_DESC(1, AX3000_CSR_BASE_ADRS_I3C1, 0, "I3C1", 200000000, &cdns_i3c_driver);
AX_I3C_DESC(2, AX3000_CSR_BASE_ADRS_I3C2, 0, "I3C2", 200000000, &cdns_i3c_driver);
AX_I3C_DESC(3, AX3000_CSR_BASE_ADRS_I3C3, 0, "I3C3", 200000000, &cdns_i3c_driver);

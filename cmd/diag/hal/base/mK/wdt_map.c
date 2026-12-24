// SPDX-License-Identifier: GPL-2.0+
/*
 * mK WDT instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_wdt.h"
#include "axiado_wdt.h"

AX_WDT_DESC(0, AX3000_CSR_BASE_ADRS_A35_WDT_1ST_LAYER, 0, NULL, 100000000, &axiado_wdt_driver);

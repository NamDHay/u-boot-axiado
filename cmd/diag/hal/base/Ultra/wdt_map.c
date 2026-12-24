// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra WDT instances (data only). IRQ numbers: Kirkwood_Interrupts_revB.md, "A53 GIC" sheet
 */

#include "ax_diag.h"
#include "ax_wdt.h"
#include "axiado_wdt.h"

AX_WDT_DESC(0, 0x48014200, 223, NULL, 100000000, &axiado_wdt_driver);
AX_WDT_DESC(1, 0x48014240, 224, NULL, 100000000, &axiado_wdt_driver);
AX_WDT_DESC(2, 0x48014280, 225, NULL, 100000000, &axiado_wdt_driver);
AX_WDT_DESC(3, 0x480142C0, 226, NULL, 100000000, &axiado_wdt_driver);

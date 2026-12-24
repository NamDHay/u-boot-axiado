// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 RTC instances (data only). IRQ numbers: same as Ultra (Kirkwood_Interrupts_revB.md, "A53 GIC" sheet)
 */

#include "ax_diag.h"
#include "ax_rtc.h"
#include "cdns_rtc.h"

AX_RTC_DESC(0, AX3000_CSR_BASE_ADRS_RTC, 141, NULL, 0, &cdns_rtc_driver);

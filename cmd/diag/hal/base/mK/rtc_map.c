// SPDX-License-Identifier: GPL-2.0+
/*
 * mK RTC instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_rtc.h"
#include "cdns_rtc.h"

AX_RTC_DESC(0, AX3000_CSR_BASE_ADRS_RTC, 0, NULL, 0, &cdns_rtc_driver);

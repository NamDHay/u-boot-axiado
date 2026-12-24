// SPDX-License-Identifier: GPL-2.0+
/*
 * mK ADC instances (data only). IRQ numbers are not in the mK address map: irq left 0. Id 0: SAR ADC. No TSADC (PMON) on mK
 */

#include "ax_diag.h"
#include "ax_adc.h"
#include "inno_saradc.h"

AX_ADC_DESC(0, AX3000_CSR_BASE_ADRS_SARADC, 0, NULL, 1000000, &inno_saradc_driver);

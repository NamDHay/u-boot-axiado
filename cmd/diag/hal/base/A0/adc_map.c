// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 ADC instances (data only). IRQ numbers: same as Ultra (Kirkwood_Interrupts_revB.md, "A53 GIC" sheet) Id 0: SAR ADC, ids 1..4: TSADC (PMON_0..3)
 */

#include "ax_diag.h"
#include "ax_adc.h"
#include "inno_saradc.h"
#include "inno_tsadc.h"

AX_ADC_DESC(0, AX3000_CSR_BASE_ADRS_SARADC, 198, NULL, 1000000, &inno_saradc_driver);
AX_ADC_DESC(1, AX3000_CSR_BASE_ADRS_PMON_0, 214, NULL, 0, &inno_tsadc_driver);
AX_ADC_DESC(2, AX3000_CSR_BASE_ADRS_PMON_1, 213, NULL, 0, &inno_tsadc_driver);
AX_ADC_DESC(3, AX3000_CSR_BASE_ADRS_PMON_2, 212, NULL, 0, &inno_tsadc_driver);
AX_ADC_DESC(4, AX3000_CSR_BASE_ADRS_PMON_3, 211, NULL, 0, &inno_tsadc_driver);

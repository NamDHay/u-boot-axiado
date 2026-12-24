// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 PWM instances (data only). IRQ numbers: same as Ultra (Kirkwood_Interrupts_revB.md, "A53 GIC" sheet)
 */

#include "ax_diag.h"
#include "ax_pwm.h"
#include "cdns_pwm.h"

AX_PWM_DESC(0, AX3000_CSR_BASE_ADRS_PWM_0, 125, "PWM0", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(1, AX3000_CSR_BASE_ADRS_PWM_1, 126, "PWM1", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(2, AX3000_CSR_BASE_ADRS_PWM_2, 127, "PWM2", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(3, AX3000_CSR_BASE_ADRS_PWM_3, 128, "PWM3", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(4, AX3000_CSR_BASE_ADRS_PWM_4, 129, "PWM4", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(5, AX3000_CSR_BASE_ADRS_PWM_5, 130, "PWM5", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(6, AX3000_CSR_BASE_ADRS_PWM_6, 131, "PWM6", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(7, AX3000_CSR_BASE_ADRS_PWM_7, 132, "PWM7", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(8, AX3000_CSR_BASE_ADRS_PWM_8, 133, "PWM8", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(9, AX3000_CSR_BASE_ADRS_PWM_9, 134, "PWM9", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(10, AX3000_CSR_BASE_ADRS_PWM_10, 135, "PWM10", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(11, AX3000_CSR_BASE_ADRS_PWM_11, 136, "PWM11", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(12, AX3000_CSR_BASE_ADRS_PWM_12, 137, "PWM12", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(13, AX3000_CSR_BASE_ADRS_PWM_13, 138, "PWM13", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(14, AX3000_CSR_BASE_ADRS_PWM_14, 139, "PWM14", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(15, AX3000_CSR_BASE_ADRS_PWM_15, 140, "PWM15", 100000000, &cdns_pwm_driver);

// SPDX-License-Identifier: GPL-2.0+
/*
 * mK PWM instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_pwm.h"
#include "cdns_pwm.h"

AX_PWM_DESC(0, AX3000_CSR_BASE_ADRS_PWM0, 0, "PWM0", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(1, AX3000_CSR_BASE_ADRS_PWM1, 0, "PWM1", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(2, AX3000_CSR_BASE_ADRS_PWM2, 0, "PWM2", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(3, AX3000_CSR_BASE_ADRS_PWM3, 0, "PWM3", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(4, AX3000_CSR_BASE_ADRS_PWM4, 0, "PWM4", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(5, AX3000_CSR_BASE_ADRS_PWM5, 0, "PWM5", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(6, AX3000_CSR_BASE_ADRS_PWM6, 0, "PWM6", 100000000, &cdns_pwm_driver);
AX_PWM_DESC(7, AX3000_CSR_BASE_ADRS_PWM7, 0, "PWM7", 100000000, &cdns_pwm_driver);

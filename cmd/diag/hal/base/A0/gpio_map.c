// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 GPIO instances (data only). IRQ numbers: same as Ultra (Kirkwood_Interrupts_revB.md, "A53 GIC" sheet)
 */

#include "ax_diag.h"
#include "ax_gpio.h"
#include "cdns_gpio.h"

AX_GPIO_DESC(0, AX3000_CSR_BASE_ADRS_GPIO_0, 215, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(1, AX3000_CSR_BASE_ADRS_GPIO_1, 216, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(2, AX3000_CSR_BASE_ADRS_GPIO_2, 217, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(3, AX3000_CSR_BASE_ADRS_GPIO_3, 218, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(4, AX3000_CSR_BASE_ADRS_GPIO_4, 219, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(5, AX3000_CSR_BASE_ADRS_GPIO_5, 220, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(6, AX3000_CSR_BASE_ADRS_GPIO_6, 221, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(7, AX3000_CSR_BASE_ADRS_GPIO_7, 222, NULL, 0, &cdns_gpio_driver);

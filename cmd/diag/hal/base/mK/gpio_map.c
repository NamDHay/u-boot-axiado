// SPDX-License-Identifier: GPL-2.0+
/*
 * mK GPIO instances (data only). IRQ numbers are not in the mK address map: irq left 0. GPIO_0, GPIO_1: SP1. GPIO_2: SP2. GPIO_3: SP0
 */

#include "ax_diag.h"
#include "ax_gpio.h"
#include "cdns_gpio.h"

AX_GPIO_DESC(0, AX3000_CSR_BASE_ADRS_GPIO_0, 0, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(1, AX3000_CSR_BASE_ADRS_GPIO_1, 0, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(2, AX3000_CSR_BASE_ADRS_GPIO_2, 0, NULL, 0, &cdns_gpio_driver);
AX_GPIO_DESC(3, AX3000_CSR_BASE_ADRS_GPIO_3, 0, NULL, 0, &cdns_gpio_driver);

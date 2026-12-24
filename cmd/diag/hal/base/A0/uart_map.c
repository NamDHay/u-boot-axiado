// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 UART instances (data only). IRQ numbers not known for A0: irq left 0 unless noted
 */

#include "ax_diag.h"
#include "ax_uart.h"
#include "cdns_uart.h"

AX_UART_DESC(0, AX3000_CSR_BASE_ADRS_UART_0, 144, "UART0", 125000000, &cdns_uart_driver);
AX_UART_DESC(1, AX3000_CSR_BASE_ADRS_UART_1, 145, "UART1", 125000000, &cdns_uart_driver);
AX_UART_DESC(2, AX3000_CSR_BASE_ADRS_UART_2, 146, "UART2", 125000000, &cdns_uart_driver);
AX_UART_DESC(3, AX3000_CSR_BASE_ADRS_UART, 146, "UART3", 125000000, &cdns_uart_driver);

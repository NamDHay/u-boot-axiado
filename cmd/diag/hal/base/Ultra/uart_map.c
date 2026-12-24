// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra UART instances (data only). IRQ numbers: Kirkwood_Interrupts_revB.md, "A53 GIC" sheet
 */

#include "ax_diag.h"
#include "ax_uart.h"
#include "cdns_uart.h"

AX_UART_DESC(0, AX3000_CSR_BASE_ADRS_UART_0, 144, "UART0", 125000000, &cdns_uart_driver);
AX_UART_DESC(1, AX3000_CSR_BASE_ADRS_UART_1, 145, "UART1", 125000000, &cdns_uart_driver);
AX_UART_DESC(2, AX3000_CSR_BASE_ADRS_UART_2, 146, "UART2", 125000000, &cdns_uart_driver);
AX_UART_DESC(3, AX3000_CSR_BASE_ADRS_UART, 202, "UART3", 125000000, &cdns_uart_driver);
AX_UART_DESC(4, AX3000_CSR_BASE_ADRS_UART_4, 240, "UART4", 125000000, &cdns_uart_driver);
AX_UART_DESC(5, AX3000_CSR_BASE_ADRS_UART_5, 241, "UART5", 125000000, &cdns_uart_driver);
AX_UART_DESC(6, AX3000_CSR_BASE_ADRS_UART_6, 242, "UART6", 125000000, &cdns_uart_driver);
AX_UART_DESC(7, AX3000_CSR_BASE_ADRS_UART_7, 243, "UART7", 125000000, &cdns_uart_driver);
AX_UART_DESC(8, AX3000_CSR_BASE_ADRS_UART_8, 244, "UART8", 125000000, &cdns_uart_driver);

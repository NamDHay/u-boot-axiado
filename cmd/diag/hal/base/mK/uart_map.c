// SPDX-License-Identifier: GPL-2.0+
/*
 * mK UART instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_uart.h"
#include "cdns_uart.h"

AX_UART_DESC(0, AX3000_CSR_BASE_ADRS_UART_0, 0, "UART0", 125000000, &cdns_uart_driver);
AX_UART_DESC(1, AX3000_CSR_BASE_ADRS_UART_1, 0, "UART1", 125000000, &cdns_uart_driver);
AX_UART_DESC(2, AX3000_CSR_BASE_ADRS_UART0, 0, "UART2", 125000000, &cdns_uart_driver);
AX_UART_DESC(3, AX3000_CSR_BASE_ADRS_UART1, 0, "UART3", 125000000, &cdns_uart_driver);
AX_UART_DESC(4, AX3000_CSR_BASE_ADRS_SP1_UART_DEC, 0, "UART4", 125000000, &cdns_uart_driver);
AX_UART_DESC(5, AX3000_CSR_BASE_ADRS_SP0_UART_DEC, 0, "UART5", 125000000, &cdns_uart_driver);

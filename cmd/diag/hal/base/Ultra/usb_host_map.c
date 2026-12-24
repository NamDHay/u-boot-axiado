// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra local xHCI ports (data only). ids 0..3 USB2P0_n, 4..5 USB3P0_n (1 MiB apart, as before). IRQ not recorded: irq left 0
 */

#include "ax_diag.h"
#include "ax_usb.h"

AX_USB_HOST_DESC(0, AX3000_CSR_BASE_ADRS_USB2P0_0, 0);
AX_USB_HOST_DESC(1, AX3000_CSR_BASE_ADRS_USB2P0_1, 0);
AX_USB_HOST_DESC(2, AX3000_CSR_BASE_ADRS_USB2P0_2, 0);
AX_USB_HOST_DESC(3, AX3000_CSR_BASE_ADRS_USB2P0_3, 0);
AX_USB_HOST_DESC(4, AX3000_CSR_BASE_ADRS_USB3P0_0, 0);
AX_USB_HOST_DESC(5, AX3000_CSR_BASE_ADRS_USB3P0_1, 0);

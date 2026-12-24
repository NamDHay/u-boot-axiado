// SPDX-License-Identifier: GPL-2.0+
/*
 * mK local xHCI ports (data only). USB2 CTRL_0 and CTRL_1, 64 KiB each. IRQ not in the address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_usb.h"

AX_USB_HOST_DESC(0, AX3000_CSR_BASE_ADRS_USB2_CTRL_0, 0);
AX_USB_HOST_DESC(1, AX3000_CSR_BASE_ADRS_USB2_CTRL_1, 0);

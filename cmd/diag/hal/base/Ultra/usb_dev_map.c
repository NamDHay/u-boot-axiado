// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra USB device controller (data only). base is 0: the register block is not fixed yet, give it on the command line (ax_usb_dev init <base>)
 */

#include "ax_diag.h"
#include "ax_usb_dev.h"

AX_USB_DEV_DESC(0, 0, 0, USB_SPEED_SUPER, &crg_udc_driver);

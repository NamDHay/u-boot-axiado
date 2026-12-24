// SPDX-License-Identifier: GPL-2.0+
/*
 * mK MBOX instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_mailbox.h"

/* mailbox not ported to mK: ax_mbox_get() returns NULL (-ENODEV) */

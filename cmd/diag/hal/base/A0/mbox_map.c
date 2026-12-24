// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 MBOX instances (data only). IRQ numbers not known for A0: irq left 0
 */

#include "ax_diag.h"
#include "ax_mailbox.h"

/* no mailbox on A0: ax_mbox_get() returns NULL (-ENODEV) */

// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra MBOX instances (data only). IRQ numbers: SP1_A53_INTID_MB_TO_A53_INTR_0
 */

#include "ax_diag.h"
#include "ax_mailbox.h"
#include "axiado_mailbox.h"

/* TX: SP0 mailbox, RX: SP1 mailbox, 12 RX interrupts from 274 */
AX_MBOX_DESC(0, AX3000_CSR_BASE_ADRS_SP0_GP_MBX, AX3000_CSR_BASE_ADRS_SP1_GP_MBX, 274, NULL, 0, &axiado_mailbox_driver);

// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra TPM instances (data only). IRQ numbers: Kirkwood_Interrupts_revB.md, "A53 GIC" sheet
 */

#include "ax_diag.h"
#include "ax_tpm.h"

/* no TPM driver yet (opentitan_tpm.c is empty): ax_tpm_get() returns NULL (-ENODEV) */

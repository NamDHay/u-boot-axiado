// SPDX-License-Identifier: GPL-2.0+
/*
 * mK TPM instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_tpm.h"

/* no TPM driver yet (opentitan_tpm.c is empty): ax_tpm_get() returns NULL (-ENODEV) */

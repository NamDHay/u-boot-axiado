// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra LTPI instance (data only). IRQ: Kirkwood_Interrupts_revB.md, "A53 GIC" sheet, ltpi_intr (272)
 */

#include "ax_diag.h"
#include "ax_ltpi.h"
#include "axiado_ltpi.h"
#include "axiado_ltpi_regs.h"

AX_LTPI_DESC(0, AX3000_CSR_BASE_ADRS_DSUB_LTPI, 272, NULL, 0, &axiado_ltpi_driver);

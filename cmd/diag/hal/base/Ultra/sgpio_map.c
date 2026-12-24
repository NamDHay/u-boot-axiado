// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra SGPIO instances (data only). IRQ numbers: Kirkwood_Interrupts_revB.md, "A53 GIC" sheet
 */

#include "ax_diag.h"
#include "ax_sgpio.h"
#include "axiado_sgpio.h"

AX_SGPIO_DESC(0, AX3000_CSR_BASE_ADRS_SGPIO_0, 157, "SGPIO0", 100000000, &axiado_sgpio_driver);
AX_SGPIO_DESC(1, AX3000_CSR_BASE_ADRS_SGPIO_1, 158, "SGPIO1", 100000000, &axiado_sgpio_driver);

// SPDX-License-Identifier: GPL-2.0+
/*
 * mK SGPIO instances (data only). IRQ numbers are not in the mK address map: irq left 0. SGPIO0, SGPIO_1: SP0. SGPIO1: SP2
 */

#include "ax_diag.h"
#include "ax_sgpio.h"
#include "axiado_sgpio.h"

AX_SGPIO_DESC(0, AX3000_CSR_BASE_ADRS_SGPIO0, 0, "SGPIO0", 100000000, &axiado_sgpio_driver);
AX_SGPIO_DESC(1, AX3000_CSR_BASE_ADRS_SGPIO_1, 0, "SGPIO1", 100000000, &axiado_sgpio_driver);
AX_SGPIO_DESC(2, AX3000_CSR_BASE_ADRS_SGPIO1, 0, "SGPIO2", 100000000, &axiado_sgpio_driver);

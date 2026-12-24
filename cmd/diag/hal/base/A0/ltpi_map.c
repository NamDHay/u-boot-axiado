// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 LTPI instance (data only). IRQ not known for A0: irq left 0
 */

#include "ax_diag.h"
#include "ax_ltpi.h"
#include "axiado_ltpi.h"
#include "axiado_ltpi_regs.h"

AX_LTPI_DESC(0, AX3000_CSR_BASE_ADRS_DSUB_LTPI, 272, NULL, 0, &axiado_ltpi_driver);

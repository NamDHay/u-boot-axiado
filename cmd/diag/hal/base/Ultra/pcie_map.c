// SPDX-License-Identifier: GPL-2.0+
/*
 * Ultra PCIe instances (data only). IRQ numbers: Kirkwood_Interrupts_revB.md, "A53 GIC" sheet, pcie_intr[4] of each port
 * id = port number: 1 = x1, 2 = x2.
 */

#include "ax_diag.h"
#include "ax_pcie.h"
#include "axiado_pcie.h"

AX_PCIE_DESC(1, AX3000_CSR_BASE_ADRS_PCIE_X1, 65, NULL, 0, &axiado_pcie_driver);
AX_PCIE_DESC(2, AX3000_CSR_BASE_ADRS_PCIE_X2, 93, NULL, 0, &axiado_pcie_driver);

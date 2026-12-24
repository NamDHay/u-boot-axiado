// SPDX-License-Identifier: GPL-2.0+
/*
 * mK PCIe instances (data only). No PCIe in the mK address map: ax_pcie_get() returns NULL (-ENODEV)
 * id = port number: 1 = x1, 2 = x2.
 */

#include "ax_diag.h"
#include "ax_pcie.h"



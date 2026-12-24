// SPDX-License-Identifier: GPL-2.0+
/*
 * mK eMMC instance (data only). No eMMC in the mK address map: ax_emmc_get() returns NULL (-ENODEV)
 * base = host controller registers, base2 = PHY.
 */

#include "ax_diag.h"
#include "ax_emmc.h"



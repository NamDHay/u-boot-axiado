// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 eMMC instance (data only). IRQ not known for A0: irq left 0
 * base = host controller registers, base2 = PHY.
 */

#include "ax_diag.h"
#include "ax_emmc.h"
#include "arasan_sdhci.h"

AX_EMMC_DESC(0, AX3000_CSR_BASE_ADRS_AHBS_EMMC, AX3000_CSR_BASE_ADRS_APBS_EMMC, 184, NULL, 0, &arasan_emmc_driver);

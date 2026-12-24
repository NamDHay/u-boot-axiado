// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 WDT instances (data only). IRQ numbers not known for A0: irq left 0 unless noted. No WDT driver enabled on A0
 */

#include "ax_diag.h"
#include "ax_wdt.h"

/* no instance on this SoC: ax_wdt_get() returns NULL (-ENODEV) */

// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 SGPIO instances (data only). IRQ numbers not known for A0: irq left 0 unless noted. No SGPIO driver enabled on A0
 */

#include "ax_diag.h"
#include "ax_sgpio.h"

/* no instance on this SoC: ax_sgpio_get() returns NULL (-ENODEV) */

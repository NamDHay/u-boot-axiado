// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 SPI instances (data only). IRQ numbers not known for A0: irq left 0
 */

#include "ax_diag.h"
#include "ax_spi.h"

/* no DWC_SPI driver enabled on A0: ax_spi_get() returns NULL (-ENODEV) */

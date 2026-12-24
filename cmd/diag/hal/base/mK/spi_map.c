// SPDX-License-Identifier: GPL-2.0+
/*
 * mK SPI instances (data only). IRQ numbers are not in the mK address map: irq left 0
 */

#include "ax_diag.h"
#include "ax_spi.h"

/* no SPI on mK: ax_spi_get() returns NULL (-ENODEV) */

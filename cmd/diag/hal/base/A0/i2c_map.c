// SPDX-License-Identifier: GPL-2.0+
/*
 * A0 I2C instances (data only). IRQ numbers not known for A0: irq left 0 unless noted. No CDNS_I2C on A0 (CMD_AX_I2C=n, base header has I2C_0..15 only)
 */

#include "ax_diag.h"
#include "ax_i2c.h"

/* no instance on this SoC: ax_i2c_get() returns NULL (-ENODEV) */

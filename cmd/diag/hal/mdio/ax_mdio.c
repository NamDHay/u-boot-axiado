// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>

#include <linux/compiler.h>

#include "ax_mdio.h"

__weak struct ax_mdio_ops mdio;

int ax_mdio_read(int bus, int addr, int devad, int reg)
{
	if (!mdio.read)
		return -EIO;

	return mdio.read(bus, addr, devad, reg);
}

int ax_mdio_write(int bus, int addr, int devad, int reg, u16 val)
{
	if (!mdio.write)
		return -EIO;

	return mdio.write(bus, addr, devad, reg, val);
}

int ax_mdio_reset(int bus)
{
	if (!mdio.reset)
		return -EIO;

	return mdio.reset(bus);
}

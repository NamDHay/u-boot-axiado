// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <linux/bitops.h>

#include "ax_mdio.h"

static struct {
	const struct ax_mdio_ops *ops;
	void *priv;
	u32 phy_mask;
} ax_mdio_buses[AX_MDIO_MAX];

int ax_mdio_register(int bus, const struct ax_mdio_ops *ops, void *priv,
		     u32 phy_mask)
{
	if (bus < 0 || bus >= AX_MDIO_MAX || !ops)
		return -EINVAL;
	if (ax_mdio_buses[bus].ops)
		return -EBUSY;

	ax_mdio_buses[bus].ops = ops;
	ax_mdio_buses[bus].priv = priv;
	ax_mdio_buses[bus].phy_mask = phy_mask;
	return 0;
}

void ax_mdio_unregister(int bus)
{
	if (bus >= 0 && bus < AX_MDIO_MAX)
		ax_mdio_buses[bus].ops = NULL;
}

/* registered bus whose PHY address is allowed, or NULL */
static const struct ax_mdio_ops *ax_mdio_ops(int bus, int addr, void **priv)
{
	if (bus < 0 || bus >= AX_MDIO_MAX || !ax_mdio_buses[bus].ops ||
	    addr < 0 || addr > 31)
		return NULL;
	if (ax_mdio_buses[bus].phy_mask &&
	    !(ax_mdio_buses[bus].phy_mask & BIT(addr)))
		return NULL;

	*priv = ax_mdio_buses[bus].priv;
	return ax_mdio_buses[bus].ops;
}

int ax_mdio_read(int bus, int addr, int devad, int reg)
{
	void *priv;
	const struct ax_mdio_ops *ops = ax_mdio_ops(bus, addr, &priv);

	if (!ops)
		return -ENODEV;
	if (!ops->read)
		return -ENOSYS;

	return ops->read(priv, addr, devad, reg);
}

int ax_mdio_write(int bus, int addr, int devad, int reg, u16 val)
{
	void *priv;
	const struct ax_mdio_ops *ops = ax_mdio_ops(bus, addr, &priv);

	if (!ops)
		return -ENODEV;
	if (!ops->write)
		return -ENOSYS;

	return ops->write(priv, addr, devad, reg, val);
}

int ax_mdio_reset(int bus)
{
	if (bus < 0 || bus >= AX_MDIO_MAX || !ax_mdio_buses[bus].ops)
		return -ENODEV;
	if (!ax_mdio_buses[bus].ops->reset)
		return -ENOSYS;

	return ax_mdio_buses[bus].ops->reset(ax_mdio_buses[bus].priv);
}

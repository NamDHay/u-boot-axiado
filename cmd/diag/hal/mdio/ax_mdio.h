// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy namhuyngn03@gmail.com
 */

#ifndef __AX_MDIO_H
#define __AX_MDIO_H

#include <linux/types.h>
#include <linux/errno.h>
#include <linux/mdio.h>

#define AX_MDIO_MAX	4

/* Vendor backend ops. priv is what the driver passed to ax_mdio_register(). */
struct ax_mdio_ops {
	int (*read)(void *priv, int addr, int devad, int reg);
	int (*write)(void *priv, int addr, int devad, int reg, u16 val);
	int (*reset)(void *priv);		/* optional */
};

/*
 * A driver registers its MDIO bus once, from its probe. bus = id used by the
 * callers; phy_mask = valid PHY addresses (bit n = addr n), 0: no filter.
 * -EBUSY: bus already registered, -EINVAL: bad id or ops.
 */
int ax_mdio_register(int bus, const struct ax_mdio_ops *ops, void *priv,
		     u32 phy_mask);
void ax_mdio_unregister(int bus);

/* -ENODEV: bus not registered or PHY address not in phy_mask */
int ax_mdio_read(int bus, int addr, int devad, int reg);
int ax_mdio_write(int bus, int addr, int devad, int reg, u16 val);
int ax_mdio_reset(int bus);

static inline int ax_mdio_read_id(int bus, int addr, int devad, u16 *id1, u16 *id2) {
    int ret;

    ret = ax_mdio_read(bus, addr, devad, MDIO_DEVID1);
    if (ret < 0) return ret;
    *id1 = ret & 0xFFFF;

    ret = ax_mdio_read(bus, addr, devad, MDIO_DEVID2);
    if (ret < 0) return ret;
    *id2 = ret & 0xFFFF;

    return 0;
}

#endif /* __AX_MDIO_H */

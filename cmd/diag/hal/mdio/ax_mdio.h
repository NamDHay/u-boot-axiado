// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy namhuyngn03@gmail.com
 */

#ifndef __MDIO_H
#define __MDIO_H

#include <linux/types.h>
#include <linux/errno.h>
#include <linux/mdio.h>

struct ax_mdio_ops {
	int (*read)(int bus, int addr, int devad, int reg);
	int (*write)(int bus, int addr, int devad, int reg, u16 val);
	int (*reset)(int bus);
};
extern struct ax_mdio_ops mdio;

static inline int ax_mdio_read(int bus, int addr, int devad, int reg) {
    if (mdio.read == NULL) return -EIO;

    return mdio.read(bus, addr, devad, reg);
}

static inline int ax_mdio_write(int bus, int addr, int devad, int reg, u16 val) {
    if (mdio.write == NULL) return -EIO;

    return mdio.write(bus, addr, devad, reg, val);
}

static inline int ax_mdio_reset(int bus) {
    if (mdio.reset == NULL) return -EIO;

    return mdio.reset(bus);
}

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

#endif /* __MDIO_H */

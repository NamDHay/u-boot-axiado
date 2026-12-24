/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Clause 22 PHY layer on top of ax_mdio, ported from U-Boot drivers/net/phy
 * (phy.c genphy + vendor drivers). No DM, no net stack: a PHY is
 * (bus, addr) on an ax_mdio bus.
 */

#ifndef __AX_PHY_H
#define __AX_PHY_H

#include <miiphy.h>
#include <phy.h>
#include <linux/iopoll.h>
#include <linker_lists.h>
#include <linux/mii.h>
#include <linux/ethtool.h>

#include "ax_mdio.h"
#include "ax_net.h"

struct ax_phy_dev;

/* Vendor PHY driver; matched on (phy_id & mask) == (uid & mask) */
struct ax_phy_driver {
	const char *name;
	u32 uid;
	u32 mask;
	u32 features;				/* PHY_GBIT_FEATURES, ... */
	ulong data;				/* driver private (chip type table, ...) */
	int (*probe)(struct ax_phy_dev *phydev);	/* optional */
	int (*config)(struct ax_phy_dev *phydev);
	int (*startup)(struct ax_phy_dev *phydev);
	int (*shutdown)(struct ax_phy_dev *phydev);
	/* optional: PHY-specific loopback; the generic BMCR loopback is used if NULL */
	int (*loopback)(struct ax_phy_dev *phydev, bool enable, int speed);
};

#define AX_PHY_DRIVER(_name)						\
	ll_entry_declare(struct ax_phy_driver, _name, ax_phy_driver)

struct ax_phy_dev {
	int bus;				/* ax_mdio bus id */
	int addr;				/* PHY address on the bus */
	u32 phy_id;
	ax_phy_interface_t interface;
	const struct ax_phy_driver *drv;
	int link;
	int speed;				/* SPEED_x */
	int duplex;				/* DUPLEX_x */
	int autoneg;				/* AUTONEG_x */
	int pause;
	int asym_pause;
	u32 supported;
	u32 advertising;
	u32 flags;
	bool is_c45;				/* found through clause 45 (10G PHY) */
	u32 mmds;				/* devices in package (MDIO_DEVS1/2), c45 only */
	ulong priv[8];				/* driver state, zeroed by ax_phy_connect() */
};

static inline bool
ax_phy_interface_is_rgmii(const struct ax_phy_dev *phydev)
{
	return phydev->interface >= AX_PHY_INTERFACE_MODE_RGMII &&
	       phydev->interface <= AX_PHY_INTERFACE_MODE_RGMII_TXID;
}

/* Raw C22 access */
int ax_phy_read(struct ax_phy_dev *phydev, int reg);
int ax_phy_write(struct ax_phy_dev *phydev, int reg, u16 val);
/* C45 access: needs a bus that supports it (devad != AX_MDIO_DEVAD_NONE) */
int ax_phy_read_mmd(struct ax_phy_dev *phydev, int devad, int reg);
int ax_phy_write_mmd(struct ax_phy_dev *phydev, int devad, int reg, u16 val);
/* read-modify-write: bits in mask are replaced by set; _changed returns 1 if the register changed */
int ax_phy_modify_mmd_changed(struct ax_phy_dev *phydev, int devad, int reg,
			      u16 mask, u16 set);
int ax_phy_modify_mmd(struct ax_phy_dev *phydev, int devad, int reg, u16 mask,
		      u16 set);
static inline int ax_phy_set_bits_mmd(struct ax_phy_dev *phydev, int devad,
				      int reg, u16 val)
{
	return ax_phy_modify_mmd(phydev, devad, reg, val, val);
}
static inline int ax_phy_clear_bits_mmd(struct ax_phy_dev *phydev, int devad,
					int reg, u16 val)
{
	return ax_phy_modify_mmd(phydev, devad, reg, val, 0);
}
/* val is the int returned by ax_phy_read_mmd(); -ETIMEDOUT if cond never holds */
#define ax_phy_read_mmd_poll_timeout(phydev, devad, reg, val, cond, sleep_us, timeout_us) \
	read_poll_timeout(ax_phy_read_mmd, val, cond, sleep_us, timeout_us, phydev, devad, reg)

/*
 * Read the ID (clause 22, else clause 45 for 10G PHYs), pick the driver
 * (generic C22 if none matches), run its probe
 */
int ax_phy_connect(struct ax_phy_dev *phydev, int bus, int addr,
		   ax_phy_interface_t interface);
int ax_phy_reset(struct ax_phy_dev *phydev);
int ax_phy_config(struct ax_phy_dev *phydev);
int ax_phy_startup(struct ax_phy_dev *phydev);	/* link, speed, duplex */
int ax_phy_shutdown(struct ax_phy_dev *phydev);
/*
 * PHY loopback (BMCR bit 14). enable: force speed (SPEED_10/100/1000) full
 * duplex and wait for link; disable: back to auto-negotiation.
 * -ETIMEDOUT: no link in loopback.
 */
int ax_phy_loopback(struct ax_phy_dev *phydev, bool enable, int speed);

/* Generic helpers the vendor drivers build on */
int ax_genphy_restart_aneg(struct ax_phy_dev *phydev);
int ax_genphy_config_aneg(struct ax_phy_dev *phydev);
int ax_genphy_update_link(struct ax_phy_dev *phydev);
int ax_genphy_parse_link(struct ax_phy_dev *phydev);
int ax_genphy_config(struct ax_phy_dev *phydev);
int ax_genphy_startup(struct ax_phy_dev *phydev);
int ax_genphy_shutdown(struct ax_phy_dev *phydev);
int ax_genphy_loopback(struct ax_phy_dev *phydev, bool enable, int speed);

#endif /* __AX_PHY_H */

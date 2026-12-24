// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Generic PHY layer; genphy code from U-Boot drivers/net/phy/phy.c
 * (Copyright 2008-2009, 2011 Freescale Semiconductor, Inc., Andy Fleming).
 */

#include <errno.h>
#include <stdio.h>
#include <linux/delay.h>

#include "ax_phy.h"

#define AX_PHY_ANEG_TIMEOUT_MS	4000
#define AX_PHY_ANEG_POLL_MS	50
#define AX_PHY_RESET_TIMEOUT_MS	500
#define AX_PHY_LB_TIMEOUT_MS	500
#define AX_PHY_LB_POLL_MS	5

int ax_phy_read(struct ax_phy_dev *phydev, int reg)
{
	return ax_mdio_read(phydev->bus, phydev->addr, AX_MDIO_DEVAD_NONE, reg);
}

int ax_phy_write(struct ax_phy_dev *phydev, int reg, u16 val)
{
	return ax_mdio_write(phydev->bus, phydev->addr, AX_MDIO_DEVAD_NONE, reg, val);
}

int ax_phy_read_mmd(struct ax_phy_dev *phydev, int devad, int reg)
{
	return ax_mdio_read(phydev->bus, phydev->addr, devad, reg);
}

int ax_phy_write_mmd(struct ax_phy_dev *phydev, int devad, int reg, u16 val)
{
	return ax_mdio_write(phydev->bus, phydev->addr, devad, reg, val);
}

int ax_phy_modify_mmd_changed(struct ax_phy_dev *phydev, int devad, int reg,
			      u16 mask, u16 set)
{
	int old, new, ret;

	old = ax_phy_read_mmd(phydev, devad, reg);
	if (old < 0)
		return old;

	new = (old & ~mask) | set;
	if (new == old)
		return 0;

	ret = ax_phy_write_mmd(phydev, devad, reg, new);
	return ret < 0 ? ret : 1;
}

int ax_phy_modify_mmd(struct ax_phy_dev *phydev, int devad, int reg, u16 mask,
		      u16 set)
{
	int ret = ax_phy_modify_mmd_changed(phydev, devad, reg, mask, set);

	return ret < 0 ? ret : 0;
}

/**
 * ax_genphy_config_advert - sanitize and advertise auto-negotiation parameters
 * @phydev: target phy_device struct
 *
 * Description: Writes MII_ADVERTISE with the appropriate values,
 *   after sanitizing the values to make sure we only advertise
 *   what is supported.  Returns < 0 on error, 0 if the PHY's advertisement
 *   hasn't changed, and > 0 if it has changed.
 */
static int ax_genphy_config_advert(struct ax_phy_dev *phydev)
{
	u32 advertise;
	int oldadv, adv, bmsr;
	int err, changed = 0;

	/* Only allow advertising what this PHY supports */
	phydev->advertising &= phydev->supported;
	advertise = phydev->advertising;

	/* Setup standard advertisement */
	adv = ax_phy_read(phydev, MII_ADVERTISE);
	oldadv = adv;

	if (adv < 0)
		return adv;

	adv &= ~(ADVERTISE_ALL | ADVERTISE_100BASE4 | ADVERTISE_PAUSE_CAP |
		 ADVERTISE_PAUSE_ASYM);
	if (advertise & ADVERTISED_10baseT_Half)
		adv |= ADVERTISE_10HALF;
	if (advertise & ADVERTISED_10baseT_Full)
		adv |= ADVERTISE_10FULL;
	if (advertise & ADVERTISED_100baseT_Half)
		adv |= ADVERTISE_100HALF;
	if (advertise & ADVERTISED_100baseT_Full)
		adv |= ADVERTISE_100FULL;
	if (advertise & ADVERTISED_Pause)
		adv |= ADVERTISE_PAUSE_CAP;
	if (advertise & ADVERTISED_Asym_Pause)
		adv |= ADVERTISE_PAUSE_ASYM;
	if (advertise & ADVERTISED_1000baseX_Half)
		adv |= ADVERTISE_1000XHALF;
	if (advertise & ADVERTISED_1000baseX_Full)
		adv |= ADVERTISE_1000XFULL;

	if (adv != oldadv) {
		err = ax_phy_write(phydev, MII_ADVERTISE, adv);

		if (err < 0)
			return err;
		changed = 1;
	}

	bmsr = ax_phy_read(phydev, MII_BMSR);
	if (bmsr < 0)
		return bmsr;

	/* Per 802.3-2008, Section 22.2.4.2.16 Extended status all
	 * 1000Mbits/sec capable PHYs shall have the BMSR_ESTATEN bit set to a
	 * logical 1.
	 */
	if (!(bmsr & BMSR_ESTATEN))
		return changed;

	/* Configure gigabit if it's supported */
	adv = ax_phy_read(phydev, MII_CTRL1000);
	oldadv = adv;

	if (adv < 0)
		return adv;

	adv &= ~(ADVERTISE_1000FULL | ADVERTISE_1000HALF);

	if (phydev->supported & (SUPPORTED_1000baseT_Half |
				SUPPORTED_1000baseT_Full)) {
		if (advertise & SUPPORTED_1000baseT_Half)
			adv |= ADVERTISE_1000HALF;
		if (advertise & SUPPORTED_1000baseT_Full)
			adv |= ADVERTISE_1000FULL;
	}

	if (adv != oldadv)
		changed = 1;

	err = ax_phy_write(phydev, MII_CTRL1000, adv);
	if (err < 0)
		return err;

	return changed;
}

/**
 * ax_genphy_setup_forced - configures/forces speed/duplex from @phydev
 * @phydev: target phy_device struct
 *
 * Description: Configures MII_BMCR to force speed/duplex
 *   to the values in phydev. Assumes that the values are valid.
 */
static int ax_genphy_setup_forced(struct ax_phy_dev *phydev)
{
	int err;
	int ctl = BMCR_ANRESTART;

	phydev->pause = 0;
	phydev->asym_pause = 0;

	if (phydev->speed == SPEED_1000)
		ctl |= BMCR_SPEED1000;
	else if (phydev->speed == SPEED_100)
		ctl |= BMCR_SPEED100;

	if (phydev->duplex == DUPLEX_FULL)
		ctl |= BMCR_FULLDPLX;

	err = ax_phy_write(phydev, MII_BMCR, ctl);

	return err;
}

/**
 * ax_genphy_restart_aneg - Enable and Restart Autonegotiation
 * @phydev: target phy_device struct
 */
int ax_genphy_restart_aneg(struct ax_phy_dev *phydev)
{
	int ctl;

	ctl = ax_phy_read(phydev, MII_BMCR);

	if (ctl < 0)
		return ctl;

	ctl |= (BMCR_ANENABLE | BMCR_ANRESTART);

	/* Don't isolate the PHY if we're negotiating */
	ctl &= ~(BMCR_ISOLATE);

	ctl = ax_phy_write(phydev, MII_BMCR, ctl);

	return ctl;
}

/**
 * ax_genphy_config_aneg - restart auto-negotiation or write BMCR
 * @phydev: target phy_device struct
 *
 * Description: If auto-negotiation is enabled, we configure the
 *   advertising, and then restart auto-negotiation.  If it is not
 *   enabled, then we write the BMCR.
 */
int ax_genphy_config_aneg(struct ax_phy_dev *phydev)
{
	int result;

	if (phydev->autoneg != AUTONEG_ENABLE)
		return ax_genphy_setup_forced(phydev);

	result = ax_genphy_config_advert(phydev);

	if (result < 0) /* error */
		return result;

	if (result == 0) {
		/*
		 * Advertisment hasn't changed, but maybe aneg was never on to
		 * begin with?  Or maybe phy was isolated?
		 */
		int ctl = ax_phy_read(phydev, MII_BMCR);

		if (ctl < 0)
			return ctl;

		if (!(ctl & BMCR_ANENABLE) || (ctl & BMCR_ISOLATE))
			result = 1; /* do restart aneg */
	}

	/*
	 * Only restart aneg if we are advertising something different
	 * than we were before.
	 */
	if (result > 0)
		result = ax_genphy_restart_aneg(phydev);

	return result;
}

/**
 * ax_genphy_update_link - update phydev->link from MII_BMSR
 *
 * Waits for auto-negotiation to complete, at most AX_PHY_ANEG_TIMEOUT_MS
 * (-ETIMEDOUT). No Ctrl+C check: this is HAL code.
 */
int ax_genphy_update_link(struct ax_phy_dev *phydev)
{
	unsigned int mii_reg;

	mii_reg = ax_phy_read(phydev, MII_BMSR);

	/* link already seen up and still up: no need to wait for aneg again */
	if (phydev->link && mii_reg & BMSR_LSTATUS)
		return 0;

	if ((phydev->autoneg == AUTONEG_ENABLE) &&
	    !(mii_reg & BMSR_ANEGCOMPLETE)) {
		u32 i = 0;

		printf("PHY%d: waiting for auto negotiation", phydev->addr);
		while (!(mii_reg & BMSR_ANEGCOMPLETE)) {
			if (i > AX_PHY_ANEG_TIMEOUT_MS / AX_PHY_ANEG_POLL_MS) {
				printf(" TIMEOUT !\n");
				phydev->link = 0;
				return -ETIMEDOUT;
			}

			if ((i++ % 10) == 0)
				printf(".");

			mii_reg = ax_phy_read(phydev, MII_BMSR);
			mdelay(AX_PHY_ANEG_POLL_MS);
		}
		printf(" done\n");
		phydev->link = 1;
	} else {
		/* read twice: the first read returns the latched link state */
		mii_reg = ax_phy_read(phydev, MII_BMSR);
		phydev->link = !!(mii_reg & BMSR_LSTATUS);
	}

	return 0;
}

/*
 * Generic function which updates the speed and duplex.  If
 * autonegotiation is enabled, it uses the AND of the link
 * partner's advertised capabilities and our advertised
 * capabilities.  If autonegotiation is disabled, we use the
 * appropriate bits in the control register.
 *
 * Stolen from Linux's mii.c and phy_device.c
 */
int ax_genphy_parse_link(struct ax_phy_dev *phydev)
{
	int mii_reg = ax_phy_read(phydev, MII_BMSR);

	/* We're using autonegotiation */
	if (phydev->autoneg == AUTONEG_ENABLE) {
		u32 lpa = 0;
		int gblpa = 0;
		u32 estatus = 0;

		/* Check for gigabit capability */
		if (phydev->supported & (SUPPORTED_1000baseT_Full |
					SUPPORTED_1000baseT_Half)) {
			/* We want a list of states supported by
			 * both PHYs in the link
			 */
			gblpa = ax_phy_read(phydev, MII_STAT1000);
			if (gblpa < 0) {
				debug("Could not read MII_STAT1000. ");
				debug("Ignoring gigabit capability\n");
				gblpa = 0;
			}
			gblpa &= ax_phy_read(phydev, MII_CTRL1000) << 2;
		}

		/* Set the baseline so we only have to set them
		 * if they're different
		 */
		phydev->speed = SPEED_10;
		phydev->duplex = DUPLEX_HALF;

		/* Check the gigabit fields */
		if (gblpa & (PHY_1000BTSR_1000FD | PHY_1000BTSR_1000HD)) {
			phydev->speed = SPEED_1000;

			if (gblpa & PHY_1000BTSR_1000FD)
				phydev->duplex = DUPLEX_FULL;

			/* We're done! */
			return 0;
		}

		lpa = ax_phy_read(phydev, MII_ADVERTISE);
		lpa &= ax_phy_read(phydev, MII_LPA);

		if (lpa & (LPA_100FULL | LPA_100HALF)) {
			phydev->speed = SPEED_100;

			if (lpa & LPA_100FULL)
				phydev->duplex = DUPLEX_FULL;

		} else if (lpa & LPA_10FULL) {
			phydev->duplex = DUPLEX_FULL;
		}

		/*
		 * Extended status may indicate that the PHY supports
		 * 1000BASE-T/X even though the 1000BASE-T registers
		 * are missing. In this case we can't tell whether the
		 * peer also supports it, so we only check extended
		 * status if the 1000BASE-T registers are actually
		 * missing.
		 */
		if ((mii_reg & BMSR_ESTATEN) && !(mii_reg & BMSR_ERCAP))
			estatus = ax_phy_read(phydev, MII_ESTATUS);

		if (estatus & (ESTATUS_1000_XFULL | ESTATUS_1000_XHALF |
				ESTATUS_1000_TFULL | ESTATUS_1000_THALF)) {
			phydev->speed = SPEED_1000;
			if (estatus & (ESTATUS_1000_XFULL | ESTATUS_1000_TFULL))
				phydev->duplex = DUPLEX_FULL;
		}

	} else {
		u32 bmcr = ax_phy_read(phydev, MII_BMCR);

		phydev->speed = SPEED_10;
		phydev->duplex = DUPLEX_HALF;

		if (bmcr & BMCR_FULLDPLX)
			phydev->duplex = DUPLEX_FULL;

		if (bmcr & BMCR_SPEED1000)
			phydev->speed = SPEED_1000;
		else if (bmcr & BMCR_SPEED100)
			phydev->speed = SPEED_100;
	}

	return 0;
}

int ax_genphy_config(struct ax_phy_dev *phydev)
{
	int val;
	u32 features;

	features = (SUPPORTED_TP | SUPPORTED_MII
			| SUPPORTED_AUI | SUPPORTED_FIBRE |
			SUPPORTED_BNC);

	/* Do we support autonegotiation? */
	val = ax_phy_read(phydev, MII_BMSR);

	if (val < 0)
		return val;

	if (val & BMSR_ANEGCAPABLE)
		features |= SUPPORTED_Autoneg;

	if (val & BMSR_100FULL)
		features |= SUPPORTED_100baseT_Full;
	if (val & BMSR_100HALF)
		features |= SUPPORTED_100baseT_Half;
	if (val & BMSR_10FULL)
		features |= SUPPORTED_10baseT_Full;
	if (val & BMSR_10HALF)
		features |= SUPPORTED_10baseT_Half;

	if (val & BMSR_ESTATEN) {
		val = ax_phy_read(phydev, MII_ESTATUS);

		if (val < 0)
			return val;

		if (val & ESTATUS_1000_TFULL)
			features |= SUPPORTED_1000baseT_Full;
		if (val & ESTATUS_1000_THALF)
			features |= SUPPORTED_1000baseT_Half;
		if (val & ESTATUS_1000_XFULL)
			features |= SUPPORTED_1000baseX_Full;
		if (val & ESTATUS_1000_XHALF)
			features |= SUPPORTED_1000baseX_Half;
	}

	phydev->supported &= features;
	phydev->advertising &= features;

	ax_genphy_config_aneg(phydev);

	return 0;
}

int ax_genphy_startup(struct ax_phy_dev *phydev)
{
	int ret;

	ret = ax_genphy_update_link(phydev);
	if (ret)
		return ret;

	return ax_genphy_parse_link(phydev);
}

int ax_genphy_shutdown(struct ax_phy_dev *phydev)
{
	return 0;
}


static const struct ax_phy_driver ax_genphy = {
	.name		= "Generic PHY",
	.features	= PHY_GBIT_FEATURES | SUPPORTED_MII | SUPPORTED_AUI |
			  SUPPORTED_FIBRE | SUPPORTED_BNC,
	.config		= ax_genphy_config,
	.startup	= ax_genphy_startup,
	.shutdown	= ax_genphy_shutdown,
};

static const struct ax_phy_driver *ax_phy_find_driver(u32 phy_id)
{
	const struct ax_phy_driver *d =
		ll_entry_start(struct ax_phy_driver, ax_phy_driver);
	int i, n = ll_entry_count(struct ax_phy_driver, ax_phy_driver);

	for (i = 0; i < n; i++, d++)
		if ((d->uid & d->mask) == (phy_id & d->mask))
			return d;

	return &ax_genphy;
}

/*
 * Clause 45 ID: devices in package from the PMA/PMD MMD, ID from the first
 * MMD that answers. 0 on success, -ENODEV if no PHY.
 */
static int ax_phy_get_id_c45(struct ax_phy_dev *phydev)
{
	int d1, d2, id1, id2, devad;

	d1 = ax_phy_read_mmd(phydev, MDIO_MMD_PMAPMD, MDIO_DEVS1);
	d2 = ax_phy_read_mmd(phydev, MDIO_MMD_PMAPMD, MDIO_DEVS2);
	if (d1 <= 0 || d1 == 0xffff || d2 < 0)
		return -ENODEV;

	phydev->mmds = (d2 & 0xffff) << 16 | (d1 & 0xffff);
	for (devad = MDIO_MMD_PMAPMD; devad < 32; devad++) {
		if (!(phydev->mmds & BIT(devad)))
			continue;
		id1 = ax_phy_read_mmd(phydev, devad, MDIO_DEVID1);
		id2 = ax_phy_read_mmd(phydev, devad, MDIO_DEVID2);
		if (id1 < 0 || id2 < 0)
			return -ENODEV;
		phydev->phy_id = (id1 & 0xffff) << 16 | (id2 & 0xffff);
		if (phydev->phy_id != 0xffffffff && phydev->phy_id != 0) {
			phydev->is_c45 = true;
			return 0;
		}
	}

	return -ENODEV;
}

int ax_phy_connect(struct ax_phy_dev *phydev, int bus, int addr,
		   ax_phy_interface_t interface)
{
	u16 id1 = 0, id2 = 0;
	int ret;

	memset(phydev, 0, sizeof(*phydev));
	phydev->bus = bus;
	phydev->addr = addr;
	phydev->interface = interface;

	ret = ax_mdio_read_id(bus, addr, AX_MDIO_DEVAD_NONE, &id1, &id2);
	phydev->phy_id = (id1 << 16) | id2;
	/* nothing answers on clause 22 (the bus floats high or low): 10G PHY? */
	if (ret || phydev->phy_id == 0xffffffff || phydev->phy_id == 0) {
		ret = ax_phy_get_id_c45(phydev);
		if (ret)
			return ret;
	}

	phydev->drv = ax_phy_find_driver(phydev->phy_id);
	phydev->supported = phydev->drv->features;
	phydev->advertising = phydev->drv->features;
	phydev->autoneg = AUTONEG_ENABLE;
	phydev->speed = SPEED_10;
	phydev->duplex = DUPLEX_HALF;

	if (phydev->drv->probe)
		return phydev->drv->probe(phydev);

	return 0;
}

int ax_phy_reset(struct ax_phy_dev *phydev)
{
	int reg, timeout = AX_PHY_RESET_TIMEOUT_MS;

	if (ax_phy_write(phydev, MII_BMCR, BMCR_RESET) < 0)
		return -EIO;

	/* BMCR_RESET is self-clearing, within 0.5 s per IEEE 802.3 */
	do {
		reg = ax_phy_read(phydev, MII_BMCR);
		if (reg < 0)
			return reg;
		if (!(reg & BMCR_RESET))
			return 0;
		udelay(1000);
	} while (--timeout);

	printf("PHY%d: reset timed out\n", phydev->addr);
	return -ETIMEDOUT;
}

int ax_genphy_loopback(struct ax_phy_dev *phydev, bool enable, int speed)
{
	int ctl, bmsr, timeout = AX_PHY_LB_TIMEOUT_MS / AX_PHY_LB_POLL_MS;

	if (!enable) {
		ctl = ax_phy_read(phydev, MII_BMCR);
		if (ctl < 0)
			return ctl;
		ctl = ax_phy_write(phydev, MII_BMCR, ctl & ~BMCR_LOOPBACK);
		if (ctl < 0)
			return ctl;
		phydev->autoneg = AUTONEG_ENABLE;
		return ax_genphy_config_aneg(phydev);
	}

	ctl = BMCR_LOOPBACK | BMCR_FULLDPLX;
	if (speed == SPEED_1000)
		ctl |= BMCR_SPEED1000;
	else if (speed == SPEED_100)
		ctl |= BMCR_SPEED100;
	else if (speed != SPEED_10)
		return -EINVAL;

	/* writing BMCR without BMCR_ANENABLE forces speed/duplex */
	ctl = ax_phy_write(phydev, MII_BMCR, ctl);
	if (ctl < 0)
		return ctl;
	phydev->autoneg = AUTONEG_DISABLE;
	phydev->speed = speed;
	phydev->duplex = DUPLEX_FULL;

	/* BMSR link is latched low: read until it reports up */
	do {
		bmsr = ax_phy_read(phydev, MII_BMSR);
		if (bmsr < 0)
			return bmsr;
		if (bmsr & BMSR_LSTATUS) {
			phydev->link = 1;
			return 0;
		}
		mdelay(AX_PHY_LB_POLL_MS);
	} while (--timeout);

	phydev->link = 0;
	return -ETIMEDOUT;
}

int ax_phy_loopback(struct ax_phy_dev *phydev, bool enable, int speed)
{
	if (phydev->drv->loopback)
		return phydev->drv->loopback(phydev, enable, speed);

	return ax_genphy_loopback(phydev, enable, speed);
}

int ax_phy_config(struct ax_phy_dev *phydev)
{
	return phydev->drv->config ? phydev->drv->config(phydev) : 0;
}

int ax_phy_startup(struct ax_phy_dev *phydev)
{
	return phydev->drv->startup ? phydev->drv->startup(phydev) : 0;
}

int ax_phy_shutdown(struct ax_phy_dev *phydev)
{
	return phydev->drv->shutdown ? phydev->drv->shutdown(phydev) : 0;
}

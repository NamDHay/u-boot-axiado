// SPDX-License-Identifier: GPL-2.0+
// SPDX-License-Identifier: GPL-2.0+
/*
 * Marvell 1G PHY drivers, ported from U-Boot drivers/net/phy/marvell.c
 * (Copyright 2010-2011 Freescale Semiconductor, Inc., Andy Fleming).
 * Changes: ax_phy/ax_mdio instead of phy_device/mii_dev, no DT
 * marvell,reg-init, no ext page read/write hooks.
 */
#include <errno.h>
#include <marvell_phy.h>
#include <stdio.h>
#include <linux/bitops.h>
#include <linux/delay.h>

#include "ax_phy.h"

#define PHY_AUTONEGOTIATE_TIMEOUT 5000

#define MII_MARVELL_PHY_PAGE		22

/* 88E1011 PHY Status Register */
#define MIIM_88E1xxx_PHY_STATUS		0x11
#define MIIM_88E1xxx_PHYSTAT_SPEED	0xc000
#define MIIM_88E1xxx_PHYSTAT_GBIT	0x8000
#define MIIM_88E1xxx_PHYSTAT_100	0x4000
#define MIIM_88E1xxx_PHYSTAT_DUPLEX	0x2000
#define MIIM_88E1xxx_PHYSTAT_SPDDONE	0x0800
#define MIIM_88E1xxx_PHYSTAT_LINK	0x0400

#define MIIM_88E1xxx_PHY_SCR		0x10
#define MIIM_88E1xxx_PHY_MDI_X_AUTO	0x0060

/* 88E1111 PHY LED Control Register */
#define MIIM_88E1111_PHY_LED_CONTROL	24
#define MIIM_88E1111_PHY_LED_DIRECT	0x4100
#define MIIM_88E1111_PHY_LED_COMBINE	0x411C

/* 88E1111 Extended PHY Specific Control Register */
#define MIIM_88E1111_PHY_EXT_CR		0x14
#define MIIM_88E1111_RX_DELAY		0x80
#define MIIM_88E1111_TX_DELAY		0x2

/* 88E1111 Extended PHY Specific Status Register */
#define MIIM_88E1111_PHY_EXT_SR		0x1b
#define MIIM_88E1111_HWCFG_MODE_MASK		0xf
#define MIIM_88E1111_HWCFG_MODE_COPPER_RGMII	0xb
#define MIIM_88E1111_HWCFG_MODE_FIBER_RGMII	0x3
#define MIIM_88E1111_HWCFG_MODE_SGMII_NO_CLK	0x4
#define MIIM_88E1111_HWCFG_MODE_COPPER_RTBI	0x9
#define MIIM_88E1111_HWCFG_FIBER_COPPER_AUTO	0x8000
#define MIIM_88E1111_HWCFG_FIBER_COPPER_RES	0x2000

#define MIIM_88E1111_COPPER		0
#define MIIM_88E1111_FIBER		1

/* 88E1118 PHY defines */
#define MIIM_88E1118_PHY_PAGE		22
#define MIIM_88E1118_PHY_LED_PAGE	3

/* 88E1121 PHY LED Control Register */
#define MIIM_88E1121_PHY_LED_CTRL	16
#define MIIM_88E1121_PHY_LED_PAGE	3
#define MIIM_88E1121_PHY_LED_DEF	0x0030

/* 88E1121 PHY IRQ Enable/Status Register */
#define MIIM_88E1121_PHY_IRQ_EN		18
#define MIIM_88E1121_PHY_IRQ_STATUS	19

#define MIIM_88E1121_PHY_PAGE		22

/* 88E1145 Extended PHY Specific Control Register */
#define MIIM_88E1145_PHY_EXT_CR 20
#define MIIM_M88E1145_RGMII_RX_DELAY	0x0080
#define MIIM_M88E1145_RGMII_TX_DELAY	0x0002

#define MIIM_88E1145_PHY_LED_CONTROL	24
#define MIIM_88E1145_PHY_LED_DIRECT	0x4100

#define MIIM_88E1145_PHY_PAGE	29
#define MIIM_88E1145_PHY_CAL_OV 30

#define MIIM_88E1149_PHY_PAGE	29

/* 88E1310 PHY defines */
#define MIIM_88E1310_PHY_LED_CTRL	16
#define MIIM_88E1310_PHY_IRQ_EN		18
#define MIIM_88E1310_PHY_RGMII_CTRL	21
#define MIIM_88E1310_PHY_PAGE		22

/* 88E151x PHY defines */
/* Page 2 registers */
#define MIIM_88E151x_PHY_MSCR		21
#define MIIM_88E151x_RGMII_RX_DELAY	BIT(5)
#define MIIM_88E151x_RGMII_TX_DELAY	BIT(4)
#define MIIM_88E151x_RGMII_RXTX_DELAY	(BIT(5) | BIT(4))
/* Page 3 registers */
#define MIIM_88E151x_LED_FUNC_CTRL	16
#define MIIM_88E151x_LED_FLD_SZ		4
#define MIIM_88E151x_LED0_OFFS		(0 * MIIM_88E151x_LED_FLD_SZ)
#define MIIM_88E151x_LED1_OFFS		(1 * MIIM_88E151x_LED_FLD_SZ)
#define MIIM_88E151x_LED0_ACT		3
#define MIIM_88E151x_LED1_100_1000_LINK	6
#define MIIM_88E151x_LED_TIMER_CTRL	18
#define MIIM_88E151x_INT_EN_OFFS	7
/* Page 18 registers */
#define MIIM_88E151x_GENERAL_CTRL	20
#define MIIM_88E151x_MODE_SGMII		1
#define MIIM_88E151x_RESET_OFFS		15

/* Marvell 88E1011S */
static int m88e1011s_config(struct ax_phy_dev *phydev)
{
	/* Reset and configure the PHY */
	ax_phy_write(phydev, MII_BMCR, BMCR_RESET);

	ax_phy_write(phydev, 0x1d, 0x1f);
	ax_phy_write(phydev, 0x1e, 0x200c);
	ax_phy_write(phydev, 0x1d, 0x5);
	ax_phy_write(phydev, 0x1e, 0);
	ax_phy_write(phydev, 0x1e, 0x100);

	ax_phy_write(phydev, MII_BMCR, BMCR_RESET);

	ax_genphy_config_aneg(phydev);

	return 0;
}

/* Parse the 88E1011's status register for speed and duplex
 * information
 */
static int m88e1xxx_parse_status(struct ax_phy_dev *phydev)
{
	unsigned int speed;
	unsigned int mii_reg;

	mii_reg = ax_phy_read(phydev, MIIM_88E1xxx_PHY_STATUS);

	if ((mii_reg & MIIM_88E1xxx_PHYSTAT_LINK) &&
	    !(mii_reg & MIIM_88E1xxx_PHYSTAT_SPDDONE)) {
		int i = 0;

		puts("Waiting for PHY realtime link");
		while (!(mii_reg & MIIM_88E1xxx_PHYSTAT_SPDDONE)) {
			/* Timeout reached ? */
			if (i > PHY_AUTONEGOTIATE_TIMEOUT) {
				puts(" TIMEOUT !\n");
				phydev->link = 0;
				return -ETIMEDOUT;
			}

			if ((i++ % 1000) == 0)
				putc('.');
			udelay(1000);
			mii_reg = ax_phy_read(phydev, MIIM_88E1xxx_PHY_STATUS);
		}
		puts(" done\n");
		mdelay(500);	/* another 500 ms (results in faster booting) */
	} else {
		if (mii_reg & MIIM_88E1xxx_PHYSTAT_LINK)
			phydev->link = 1;
		else
			phydev->link = 0;
	}

	if (mii_reg & MIIM_88E1xxx_PHYSTAT_DUPLEX)
		phydev->duplex = DUPLEX_FULL;
	else
		phydev->duplex = DUPLEX_HALF;

	speed = mii_reg & MIIM_88E1xxx_PHYSTAT_SPEED;

	switch (speed) {
	case MIIM_88E1xxx_PHYSTAT_GBIT:
		phydev->speed = SPEED_1000;
		break;
	case MIIM_88E1xxx_PHYSTAT_100:
		phydev->speed = SPEED_100;
		break;
	default:
		phydev->speed = SPEED_10;
		break;
	}

	return 0;
}

static int m88e1011s_startup(struct ax_phy_dev *phydev)
{
	int ret;

	ret = ax_genphy_update_link(phydev);
	if (ret)
		return ret;

	return m88e1xxx_parse_status(phydev);
}

/* Marvell 88E1111S */
static int m88e1111s_config(struct ax_phy_dev *phydev)
{
	int reg;

	if (ax_phy_interface_is_rgmii(phydev)) {
		reg = ax_phy_read(phydev, MIIM_88E1111_PHY_EXT_CR);
		if ((phydev->interface == AX_PHY_INTERFACE_MODE_RGMII) ||
		    (phydev->interface == AX_PHY_INTERFACE_MODE_RGMII_ID)) {
			reg |= (MIIM_88E1111_RX_DELAY | MIIM_88E1111_TX_DELAY);
		} else if (phydev->interface == AX_PHY_INTERFACE_MODE_RGMII_RXID) {
			reg &= ~MIIM_88E1111_TX_DELAY;
			reg |= MIIM_88E1111_RX_DELAY;
		} else if (phydev->interface == AX_PHY_INTERFACE_MODE_RGMII_TXID) {
			reg &= ~MIIM_88E1111_RX_DELAY;
			reg |= MIIM_88E1111_TX_DELAY;
		}

		ax_phy_write(phydev, MIIM_88E1111_PHY_EXT_CR, reg);

		reg = ax_phy_read(phydev, MIIM_88E1111_PHY_EXT_SR);

		reg &= ~(MIIM_88E1111_HWCFG_MODE_MASK);

		if (reg & MIIM_88E1111_HWCFG_FIBER_COPPER_RES)
			reg |= MIIM_88E1111_HWCFG_MODE_FIBER_RGMII;
		else
			reg |= MIIM_88E1111_HWCFG_MODE_COPPER_RGMII;

		ax_phy_write(phydev, MIIM_88E1111_PHY_EXT_SR, reg);
	}

	if (phydev->interface == AX_PHY_INTERFACE_MODE_SGMII) {
		reg = ax_phy_read(phydev, MIIM_88E1111_PHY_EXT_SR);

		reg &= ~(MIIM_88E1111_HWCFG_MODE_MASK);
		reg |= MIIM_88E1111_HWCFG_MODE_SGMII_NO_CLK;
		reg |= MIIM_88E1111_HWCFG_FIBER_COPPER_AUTO;

		ax_phy_write(phydev, MIIM_88E1111_PHY_EXT_SR, reg);
	}

	if (phydev->interface == AX_PHY_INTERFACE_MODE_RTBI) {
		reg = ax_phy_read(phydev, MIIM_88E1111_PHY_EXT_CR);
		reg |= (MIIM_88E1111_RX_DELAY | MIIM_88E1111_TX_DELAY);
		ax_phy_write(phydev, MIIM_88E1111_PHY_EXT_CR, reg);

		reg = ax_phy_read(phydev, MIIM_88E1111_PHY_EXT_SR);
		reg &= ~(MIIM_88E1111_HWCFG_MODE_MASK |
			MIIM_88E1111_HWCFG_FIBER_COPPER_RES);
		reg |= 0x7 | MIIM_88E1111_HWCFG_FIBER_COPPER_AUTO;
		ax_phy_write(phydev, MIIM_88E1111_PHY_EXT_SR, reg);

		/* soft reset */
		ax_phy_reset(phydev);

		reg = ax_phy_read(phydev, MIIM_88E1111_PHY_EXT_SR);
		reg &= ~(MIIM_88E1111_HWCFG_MODE_MASK |
			 MIIM_88E1111_HWCFG_FIBER_COPPER_RES);
		reg |= MIIM_88E1111_HWCFG_MODE_COPPER_RTBI |
			MIIM_88E1111_HWCFG_FIBER_COPPER_AUTO;
		ax_phy_write(phydev, MIIM_88E1111_PHY_EXT_SR, reg);
	}

	/* soft reset */
	ax_phy_reset(phydev);

	ax_genphy_config_aneg(phydev);
	ax_genphy_restart_aneg(phydev);

	return 0;
}

/**
 * m88e151x_phy_writebits - write bits to a register
 */
static void m88e151x_phy_writebits(struct ax_phy_dev *phydev,
			    u8 reg_num, u16 offset, u16 len, u16 data)
{
	u16 reg, mask;

	if ((len + offset) >= 16)
		mask = 0 - (1 << offset);
	else
		mask = (1 << (len + offset)) - (1 << offset);

	reg = ax_phy_read(phydev, reg_num);

	reg &= ~mask;
	reg |= data << offset;

	ax_phy_write(phydev, reg_num, reg);
}

static int m88e151x_config(struct ax_phy_dev *phydev)
{
	u16 reg;

	/*
	 * As per Marvell Release Notes - Alaska 88E1510/88E1518/88E1512
	 * /88E1514 Rev A0, Errata Section 3.1
	 */

	/* EEE initialization */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x00ff);
	ax_phy_write(phydev, 17, 0x214B);
	ax_phy_write(phydev, 16, 0x2144);
	ax_phy_write(phydev, 17, 0x0C28);
	ax_phy_write(phydev, 16, 0x2146);
	ax_phy_write(phydev, 17, 0xB233);
	ax_phy_write(phydev, 16, 0x214D);
	ax_phy_write(phydev, 17, 0xCC0C);
	ax_phy_write(phydev, 16, 0x2159);
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0000);

	/* SGMII-to-Copper mode initialization */
	if (phydev->interface == AX_PHY_INTERFACE_MODE_SGMII) {
		/* Select page 18 */
		ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 18);

		/* In reg 20, write MODE[2:0] = 0x1 (SGMII to Copper) */
		m88e151x_phy_writebits(phydev, MIIM_88E151x_GENERAL_CTRL,
				       0, 3, MIIM_88E151x_MODE_SGMII);

		/* PHY reset is necessary after changing MODE[2:0] */
		m88e151x_phy_writebits(phydev, MIIM_88E151x_GENERAL_CTRL,
				       MIIM_88E151x_RESET_OFFS, 1, 1);

		/* Reset page selection */
		ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0);

		udelay(100);
	}

	if (phydev->interface == AX_PHY_INTERFACE_MODE_SGMII) {
		reg = ax_phy_read(phydev, MIIM_88E1111_PHY_EXT_SR);

		reg &= ~(MIIM_88E1111_HWCFG_MODE_MASK);
		reg |= MIIM_88E1111_HWCFG_MODE_SGMII_NO_CLK;
		reg |= MIIM_88E1111_HWCFG_FIBER_COPPER_AUTO;

		ax_phy_write(phydev, MIIM_88E1111_PHY_EXT_SR, reg);
	}

	if (ax_phy_interface_is_rgmii(phydev)) {
		ax_phy_write(phydev, MII_MARVELL_PHY_PAGE, 2);

		reg = ax_phy_read(phydev, MIIM_88E151x_PHY_MSCR);
		reg &= ~MIIM_88E151x_RGMII_RXTX_DELAY;
		if (phydev->interface == AX_PHY_INTERFACE_MODE_RGMII_ID)
			reg |= MIIM_88E151x_RGMII_RXTX_DELAY;
		else if (phydev->interface == AX_PHY_INTERFACE_MODE_RGMII_RXID)
			reg |= MIIM_88E151x_RGMII_RX_DELAY;
		else if (phydev->interface == AX_PHY_INTERFACE_MODE_RGMII_TXID)
			reg |= MIIM_88E151x_RGMII_TX_DELAY;
		ax_phy_write(phydev, MIIM_88E151x_PHY_MSCR, reg);

		ax_phy_write(phydev, MII_MARVELL_PHY_PAGE, 0);
	}

	/* soft reset */
	ax_phy_reset(phydev);

	ax_genphy_config_aneg(phydev);
	ax_genphy_restart_aneg(phydev);

	return 0;
}

/* Marvell 88E1118 */
static int m88e1118_config(struct ax_phy_dev *phydev)
{
	/* Change Page Number */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0002);
	/* Delay RGMII TX and RX */
	ax_phy_write(phydev, 0x15, 0x1070);
	/* Change Page Number */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0003);
	/* Adjust LED control */
	ax_phy_write(phydev, 0x10, 0x021e);
	/* Change Page Number */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0000);

	return ax_genphy_config_aneg(phydev);
}

static int m88e1118_startup(struct ax_phy_dev *phydev)
{
	int ret;

	/* Change Page Number */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0000);

	ret = ax_genphy_update_link(phydev);
	if (ret)
		return ret;

	return m88e1xxx_parse_status(phydev);
}

/* Marvell 88E1121R */
static int m88e1121_config(struct ax_phy_dev *phydev)
{
	int pg;

	/* Configure the PHY */
	ax_genphy_config_aneg(phydev);

	/* Switch the page to access the led register */
	pg = ax_phy_read(phydev, MIIM_88E1121_PHY_PAGE);
	ax_phy_write(phydev, MIIM_88E1121_PHY_PAGE,
		  MIIM_88E1121_PHY_LED_PAGE);
	/* Configure leds */
	ax_phy_write(phydev, MIIM_88E1121_PHY_LED_CTRL,
		  MIIM_88E1121_PHY_LED_DEF);
	/* Restore the page pointer */
	ax_phy_write(phydev, MIIM_88E1121_PHY_PAGE, pg);

	/* Disable IRQs and de-assert interrupt */
	ax_phy_write(phydev, MIIM_88E1121_PHY_IRQ_EN, 0);
	ax_phy_read(phydev, MIIM_88E1121_PHY_IRQ_STATUS);

	return 0;
}

/* Marvell 88E1145 */
static int m88e1145_config(struct ax_phy_dev *phydev)
{
	int reg;

	/* Errata E0, E1 */
	ax_phy_write(phydev, MIIM_88E1145_PHY_PAGE, 0x001b);
	ax_phy_write(phydev, MIIM_88E1145_PHY_CAL_OV, 0x418f);
	ax_phy_write(phydev, MIIM_88E1145_PHY_PAGE, 0x0016);
	ax_phy_write(phydev, MIIM_88E1145_PHY_CAL_OV, 0xa2da);

	ax_phy_write(phydev, MIIM_88E1xxx_PHY_SCR,
		  MIIM_88E1xxx_PHY_MDI_X_AUTO);

	reg = ax_phy_read(phydev, MIIM_88E1145_PHY_EXT_CR);
	if (phydev->interface == AX_PHY_INTERFACE_MODE_RGMII_ID)
		reg |= MIIM_M88E1145_RGMII_RX_DELAY |
			MIIM_M88E1145_RGMII_TX_DELAY;
	ax_phy_write(phydev, MIIM_88E1145_PHY_EXT_CR, reg);

	ax_genphy_config_aneg(phydev);

	/* soft reset */
	reg = ax_phy_read(phydev, MII_BMCR);
	reg |= BMCR_RESET;
	ax_phy_write(phydev, MII_BMCR, reg);

	return 0;
}

static int m88e1145_startup(struct ax_phy_dev *phydev)
{
	int ret;

	ret = ax_genphy_update_link(phydev);
	if (ret)
		return ret;

	ax_phy_write(phydev, MIIM_88E1145_PHY_LED_CONTROL,
		  MIIM_88E1145_PHY_LED_DIRECT);
	return m88e1xxx_parse_status(phydev);
}

/* Marvell 88E1149S */
static int m88e1149_config(struct ax_phy_dev *phydev)
{
	ax_phy_write(phydev, MIIM_88E1149_PHY_PAGE, 0x1f);
	ax_phy_write(phydev, 0x1e, 0x200c);
	ax_phy_write(phydev, MIIM_88E1149_PHY_PAGE, 0x5);
	ax_phy_write(phydev, 0x1e, 0x0);
	ax_phy_write(phydev, 0x1e, 0x100);

	ax_genphy_config_aneg(phydev);

	ax_phy_reset(phydev);

	return 0;
}

/* Marvell 88E1240 */
static int m88e1240_config(struct ax_phy_dev *phydev)
{
	ax_genphy_config_aneg(phydev);

	return 0;
}

/* Marvell 88E1310 */
static int m88e1310_config(struct ax_phy_dev *phydev)
{
	u16 reg;

	/* LED link and activity */
	ax_phy_write(phydev, MIIM_88E1310_PHY_PAGE, 0x0003);
	reg = ax_phy_read(phydev, MIIM_88E1310_PHY_LED_CTRL);
	reg = (reg & ~0xf) | 0x1;
	ax_phy_write(phydev, MIIM_88E1310_PHY_LED_CTRL, reg);

	/* Set LED2/INT to INT mode, low active */
	ax_phy_write(phydev, MIIM_88E1310_PHY_PAGE, 0x0003);
	reg = ax_phy_read(phydev, MIIM_88E1310_PHY_IRQ_EN);
	reg = (reg & 0x77ff) | 0x0880;
	ax_phy_write(phydev, MIIM_88E1310_PHY_IRQ_EN, reg);

	/* Set RGMII delay */
	ax_phy_write(phydev, MIIM_88E1310_PHY_PAGE, 0x0002);
	reg = ax_phy_read(phydev, MIIM_88E1310_PHY_RGMII_CTRL);
	reg |= 0x0030;
	ax_phy_write(phydev, MIIM_88E1310_PHY_RGMII_CTRL, reg);

	/* Ensure to return to page 0 */
	ax_phy_write(phydev, MIIM_88E1310_PHY_PAGE, 0x0000);

	return ax_genphy_config_aneg(phydev);
}

static int m88e1680_config(struct ax_phy_dev *phydev)
{
	/*
	 * As per Marvell Release Notes - Alaska V 88E1680 Rev A2
	 * Errata Section 4.1
	 */
	u16 reg;
	int res;

	/* Matrix LED mode (not neede if single LED mode is used */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0004);
	reg = ax_phy_read(phydev, 27);
	reg |= (1 << 5);
	ax_phy_write(phydev, 27, reg);

	/* QSGMII TX amplitude change */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x00fd);
	ax_phy_write(phydev, 8, 0x0b53);
	ax_phy_write(phydev, 7, 0x200d);
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0000);

	/* EEE initialization */
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x00ff);
	ax_phy_write(phydev, 17, 0xb030);
	ax_phy_write(phydev, 16, 0x215c);
	ax_phy_write(phydev, 22, 0x00fc);
	ax_phy_write(phydev, 24, 0x888c);
	ax_phy_write(phydev, 25, 0x888c);
	ax_phy_write(phydev, MIIM_88E1118_PHY_PAGE, 0x0000);
	ax_phy_write(phydev, 0, 0x9140);

	res = ax_genphy_config_aneg(phydev);
	if (res < 0)
		return res;

	/* soft reset */
	reg = ax_phy_read(phydev, MII_BMCR);
	reg |= BMCR_RESET;
	ax_phy_write(phydev, MII_BMCR, reg);

	return 0;
}

AX_PHY_DRIVER(m88e1011s) = {
	.name = "Marvell 88E1011S",
	.uid = MARVELL_PHY_ID_88E1101,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1011s_config,
	.startup = &m88e1011s_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1111s) = {
	.name = "Marvell 88E1111S",
	.uid = MARVELL_PHY_ID_88E1111,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1111s_config,
	.startup = &m88e1011s_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1118) = {
	.name = "Marvell 88E1118",
	.uid = MARVELL_PHY_ID_88E1118,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1118_config,
	.startup = &m88e1118_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1118r) = {
	.name = "Marvell 88E1118R",
	.uid = MARVELL_PHY_ID_88E1116R,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1118_config,
	.startup = &m88e1118_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1121r) = {
	.name = "Marvell 88E1121R",
	.uid = MARVELL_PHY_ID_88E1121R,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1121_config,
	.startup = &ax_genphy_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1145) = {
	.name = "Marvell 88E1145",
	.uid = MARVELL_PHY_ID_88E1145,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1145_config,
	.startup = &m88e1145_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1149s) = {
	.name = "Marvell 88E1149S",
	.uid = 0x01410ca0,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1149_config,
	.startup = &m88e1011s_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1240) = {
	.name = "Marvell 88E1240",
	.uid = MARVELL_PHY_ID_88E1240,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1240_config,
	.startup = &m88e1011s_startup,
	.shutdown = &ax_genphy_shutdown,
};

#define MIIM_88E151x_MSCR2_PAGE		0
#define MIIM_88E151x_MSCR2		    0
#define MIIM_88E151x_MSCR2_SPEED	(BMCR_SPEED1000 | BMCR_SPEED100)
#define M88E151x_RESET_TIMEOUT_US	500000
#define M88E151x_LB_1G_SETTLE_MS	1000
#define M88E151x_LB_LINK_TIMEOUT_US	2000000
#define MIIM_88E151x_FIBER_PAGE		1
#define MIIM_88E151x_FIBER_STATUS	17
/* 17_1: SGMII side. Bit 11 (resolved) stays 0 when the AN bypass timer ended the wait */
#define M88E151x_FIBER_SYNC		BIT(5)
#define M88E151x_FIBER_LINK		BIT(10)

/*
 * 88E151x PHY loopback (BMCR 0.14, no cable and no RJ45 plug needed), same
 * sequence as Linux m88e1510_loopback(): force the speed in BMCR and in the
 * MAC interface speed of page 2 reg 21, soft reset to apply it, then set the
 * loopback bit. 1G needs a delay between the reset and the loopback bit.
 * Disable: clear the bit and restart auto-negotiation.
 */
/* Fiber Specific Status Register (page 1, reg 17), back on page 0 */
static int m88e151x_fiber_status(struct ax_phy_dev *phydev)
{
	int val;

	if (ax_phy_write(phydev, MII_MARVELL_PHY_PAGE, MIIM_88E151x_FIBER_PAGE) < 0)
		return -EIO;
	val = ax_phy_read(phydev, MIIM_88E151x_FIBER_STATUS);
	ax_phy_write(phydev, MII_MARVELL_PHY_PAGE, 0);

	return val;
}

static int m88e151x_loopback(struct ax_phy_dev *phydev, bool enable, int speed)
{
	u16 bmcr;
	int ctl, ret;

	ret = ax_phy_write(phydev, MII_MARVELL_PHY_PAGE, 0);
	if (ret < 0)
		return ret;

	ctl = ax_phy_read(phydev, MII_BMCR);
	if (ctl < 0)
		return ctl;

	if (!enable) {
		ret = ax_phy_write(phydev, MII_BMCR, ctl & ~BMCR_LOOPBACK);
		if (ret < 0)
			return ret;
		phydev->autoneg = AUTONEG_ENABLE;
		return ax_genphy_config_aneg(phydev);
	}

	if (speed == SPEED_1000)
		bmcr = BMCR_SPEED1000;
	else if (speed == SPEED_100)
		bmcr = BMCR_SPEED100;
	else
		bmcr = 0;
	bmcr |= BMCR_FULLDPLX;	/* no ANENABLE: forced speed */

	ret = ax_phy_write(phydev, MII_BMCR, bmcr);
	if (ret < 0)
		return ret;

	ret = ax_phy_write(phydev, MII_MARVELL_PHY_PAGE,
			   MIIM_88E151x_MSCR2_PAGE);
	if (ret < 0)
		return ret;
	ctl = ax_phy_read(phydev, MIIM_88E151x_MSCR2);
	if (ctl >= 0)
		ret = ax_phy_write(phydev, MIIM_88E151x_MSCR2,
				   (ctl & ~MIIM_88E151x_MSCR2_SPEED) |
				   (bmcr & MIIM_88E151x_MSCR2_SPEED));
	ax_phy_write(phydev, MII_MARVELL_PHY_PAGE, 0);
	if (ctl < 0)
		return ctl;
	if (ret < 0)
		return ret;

	/* soft reset applies the speed; BMCR keeps the speed bits */
	ret = ax_phy_write(phydev, MII_BMCR, bmcr | BMCR_RESET);
	if (ret < 0)
		return ret;
	ret = read_poll_timeout(ax_phy_read, ctl, ctl < 0 || !(ctl & BMCR_RESET),
				1000, M88E151x_RESET_TIMEOUT_US, phydev, MII_BMCR);
	if (ret || ctl < 0) {
		printf("88E151x: reset before loopback failed (%d)\n", ret ? ret : ctl);
		return ret ? ret : ctl;
	}

	if (speed == SPEED_1000)
		mdelay(M88E151x_LB_1G_SETTLE_MS);

	ret = ax_phy_write(phydev, MII_BMCR, bmcr | BMCR_LOOPBACK);
	if (ret < 0)
		return ret;
	phydev->autoneg = AUTONEG_DISABLE;
	phydev->speed = speed;
	phydev->duplex = DUPLEX_FULL;

	/*
	 * Loopback restarts the SGMII side: it passes no frames until it is in
	 * sync and linked (AN bypass timer, about 200 ms).
	 */
	ret = read_poll_timeout(m88e151x_fiber_status, ctl,
				ctl < 0 || (ctl & (M88E151x_FIBER_SYNC | M88E151x_FIBER_LINK)) ==
				(M88E151x_FIBER_SYNC | M88E151x_FIBER_LINK),
				10000, M88E151x_LB_LINK_TIMEOUT_US, phydev);
	if (ret || ctl < 0) {
		printf("88E151x: SGMII side not linked in loopback (17_1 = 0x%x)\n", ctl);
		return ret ? ret : ctl;
	}

	return 0;
}

AX_PHY_DRIVER(m88e151x) = {
	.name = "Marvell 88E151x",
	.uid = MARVELL_PHY_ID_88E1510,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e151x_config,
	.startup = &m88e1011s_startup,
	.shutdown = &ax_genphy_shutdown,
	.loopback = &m88e151x_loopback,
};

AX_PHY_DRIVER(m88e1310) = {
	.name = "Marvell 88E1310",
	.uid = MARVELL_PHY_ID_88E1318S,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1310_config,
	.startup = &m88e1011s_startup,
	.shutdown = &ax_genphy_shutdown,
};

AX_PHY_DRIVER(m88e1680) = {
	.name = "Marvell 88E1680",
	.uid = 0x01410ed0,
	.mask = MARVELL_PHY_ID_MASK,
	.features = PHY_GBIT_FEATURES,
	.config = &m88e1680_config,
	.startup = &ax_genphy_startup,
	.shutdown = &ax_genphy_shutdown,
};

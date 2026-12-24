// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * TI DP83822 10/100 PHY (RMII). The MII mode (RMII, 50 MHz ref clock) comes
 * from the PHY straps, so the generic C22 code does the rest. PHYID
 * 0x2000a240, the low nibble is the silicon revision.
 *
 * Loopback: the datasheet (7.4.8.1) wants Auto-MDIX off before a loopback is
 * set, so PHYCR (0x19) bit 15 (Auto MDI/X) and bit 14 (Force MDI/X) are
 * cleared first. Auto-MDIX is re-enabled when the loopback is removed.
 *
 * RMII: the config sets RCSR (0x17) bit 5, then does the two writes the
 * datasheet asks for after that: 0x4300 to extended reg 0x0462 (IOCTRL2, via
 * REGCR/ADDAR, DEVAD 31 since the shim MDIO has no clause 45) and 0x4000 to
 * PHYRCR (0x1F, digital restart).
 */
#include "ax_phy.h"

#define DP83822_REGCR		0x0d
#define DP83822_ADDAR		0x0e
#define DP83822_REGCR_ADDR	0x001f		/* address function, DEVAD 31 */
#define DP83822_REGCR_DATA	0x401f		/* data, no post increment, DEVAD 31 */
#define DP83822_RCSR		0x17
#define DP83822_RCSR_RMII_EN	BIT(5)
#define DP83822_IOCTRL2		0x0462
#define DP83822_IOCTRL2_RMII	0x4300
#define DP83822_PHYRCR		0x1f
#define DP83822_PHYRCR_RESTART	BIT(14)		/* digital restart, self clearing */
#define DP83822_RESTART_TIMEOUT_US	100000
#define DP83822_PHYCR		0x19
#define DP83822_PHYCR_AUTO_MDIX	BIT(15)
#define DP83822_PHYCR_FORCE_MDIX	BIT(14)

static int dp83822_write_ext(struct ax_phy_dev *phydev, u16 reg, u16 val)
{
	int ret;

	ret = ax_phy_write(phydev, DP83822_REGCR, DP83822_REGCR_ADDR);
	if (!ret)
		ret = ax_phy_write(phydev, DP83822_ADDAR, reg);
	if (!ret)
		ret = ax_phy_write(phydev, DP83822_REGCR, DP83822_REGCR_DATA);
	if (!ret)
		ret = ax_phy_write(phydev, DP83822_ADDAR, val);
	return ret;
}

static int dp83822_rmii_enable(struct ax_phy_dev *phydev)
{
	int ret, val;

	val = ax_phy_read(phydev, DP83822_RCSR);
	if (val < 0)
		return val;
	ret = ax_phy_write(phydev, DP83822_RCSR, val | DP83822_RCSR_RMII_EN);
	if (ret < 0)
		return ret;

	ret = dp83822_write_ext(phydev, DP83822_IOCTRL2, DP83822_IOCTRL2_RMII);
	if (ret < 0)
		return ret;

	ret = ax_phy_write(phydev, DP83822_PHYRCR, DP83822_PHYRCR_RESTART);
	if (ret < 0)
		return ret;

	ret = read_poll_timeout(ax_phy_read, val,
				val < 0 || !(val & DP83822_PHYRCR_RESTART),
				1000, DP83822_RESTART_TIMEOUT_US, phydev,
				DP83822_PHYRCR);
	if (ret) {
		printf("dp83822: digital restart timeout (PHYRCR 0x%x)\n", val);
		return ret;
	}
	return val < 0 ? val : 0;
}

static int dp83822_config(struct ax_phy_dev *phydev)
{
	int ret;

	if (phydev->interface == AX_PHY_INTERFACE_MODE_RMII) {
		ret = dp83822_rmii_enable(phydev);
		if (ret < 0)
			return ret;
	}

	return ax_genphy_config(phydev);
}

static int dp83822_loopback(struct ax_phy_dev *phydev, bool enable, int speed)
{
	int ret, phycr;

	if (enable && speed != SPEED_10 && speed != SPEED_100)
		return -EINVAL;

	phycr = ax_phy_read(phydev, DP83822_PHYCR);
	if (phycr < 0)
		return phycr;

	if (enable) {
		phycr &= ~(DP83822_PHYCR_AUTO_MDIX | DP83822_PHYCR_FORCE_MDIX);
		ret = ax_phy_write(phydev, DP83822_PHYCR, phycr);
		if (ret < 0)
			return ret;
		return ax_genphy_loopback(phydev, true, speed);
	}

	ret = ax_genphy_loopback(phydev, false, speed);
	if (ret < 0)
		return ret;
	return ax_phy_write(phydev, DP83822_PHYCR,
			    phycr | DP83822_PHYCR_AUTO_MDIX);
}

AX_PHY_DRIVER(dp83822) = {
	.name = "TI DP83822",
	.uid = 0x2000a240,
	.mask = 0xfffffff0,
	.features = PHY_BASIC_FEATURES,
	.config = &dp83822_config,
	.startup = &ax_genphy_startup,
	.shutdown = &ax_genphy_shutdown,
	.loopback = &dp83822_loopback,
};

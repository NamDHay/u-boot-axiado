// SPDX-License-Identifier: GPL-2.0+
#include <time.h>
#include <linux/errno.h>
#include <linux/string.h>
#include "eth_mdio.h"
/* packet generator burst size used by the CRC error test: 1 packet */
#define ETH_PACKET_CRC_ERROR	0x1
#define MDIO_WAIT_TIMEOUT_MS	100

static bool mdio_timeout_reported;

static u32 mdio_base(u8 mac_idx)
{
	return XGMII_MAC_BASE + (mac_idx * MAC_CONFIG_BYTE_CNT);
}

static int mdio_wait(u8 mac_idx)
{
	u32 mac_base = mdio_base(mac_idx);
	u32 temp = 0x0001; //MDIO Busy bit 0
	ulong start = get_timer(0);

	while ((temp & 0x0001) == 0x0001) {
		temp = readl(mac_base+R_MDIO_CFG_STATUS);
		if ((temp & 0x0001) && get_timer(start) > MDIO_WAIT_TIMEOUT_MS) {
			if (!mdio_timeout_reported)
				printf("MDIO busy timeout (MDIO base 0x%x)\n", mac_base);
			mdio_timeout_reported = true;
			return -ETIMEDOUT;
		}
	}
	mdio_timeout_reported = false;
	return 0;
}

enum hcp_mdio_mode {
	HCP_MDIO_MODE_NONE,
	HCP_MDIO_MODE_C22,
	HCP_MDIO_MODE_C45,
};

static enum hcp_mdio_mode hcp_mdio_mode[GMII_PORT_COUNT + 1];

static bool hcp_mdio_bus_valid(int bus)
{
	return bus >= 0 && bus <= GMII_PORT_COUNT;
}

static int hcp_mdio_set_mode(int bus, bool c45)
{
	enum hcp_mdio_mode mode = c45 ? HCP_MDIO_MODE_C45 : HCP_MDIO_MODE_C22;
	u32 base = mdio_base(bus);
	u32 cfg;
	int ret;

	if (hcp_mdio_mode[bus] == mode)
		return 0;

	if (c45) {
		cfg = readl(base + R_MDIO_CFG_STATUS) | (1 << 6);
		printf("MDIO bus %d C45 cfg: 0x%x\n", bus, cfg);
		writel(cfg, base + R_MDIO_CFG_STATUS);
	} else {
		writel(0x0b1c, base + R_MDIO_CFG_STATUS);
	}
	ret = mdio_wait(bus);
	if (ret)
		return ret;
	hcp_mdio_mode[bus] = mode;
	return 0;
}

static int hcp_mdio_read(int bus, int addr, int devad, int reg)
{
	bool c45 = devad != MDIO_DEVAD_NONE;
	u32 base;
	int ret;

	if (!hcp_mdio_bus_valid(bus))
		return -EINVAL;

	ret = hcp_mdio_set_mode(bus, c45);
	if (ret)
		return ret;
	base = mdio_base(bus);

	ret = mdio_wait(bus);
	if (ret)
		return ret;
	if (!c45) {
		writel((1 << 15) | ((addr & 0x1F) << 5) | (reg & 0x1F),
		       base + R_MDIO_COMMAND);
		ret = mdio_wait(bus);
		if (ret)
			return ret;
		return readl(base + R_MDIO_DATA) & 0xFFFF;
	}

	writel((addr << 5) | devad, base + R_MDIO_COMMAND);
	writel(reg, base + R_MDIO_REGADDR);
	ret = mdio_wait(bus);
	if (ret)
		return ret;
	writel(0x8000 | (addr << 5) | devad, base + R_MDIO_COMMAND);
	ret = mdio_wait(bus);
	if (ret)
		return ret;
	return readl(base + R_MDIO_DATA) & 0xFFFF;
}

static int hcp_mdio_write(int bus, int addr, int devad, int reg, u16 val)
{
	bool c45 = devad != MDIO_DEVAD_NONE;
	u32 base;
	int ret;

	if (!hcp_mdio_bus_valid(bus))
		return -EINVAL;

	ret = hcp_mdio_set_mode(bus, c45);
	if (ret)
		return ret;
	base = mdio_base(bus);

	ret = mdio_wait(bus);
	if (ret)
		return ret;
	if (!c45) {
		writel(((addr & 0x1F) << 5) | (reg & 0x1F),
		       base + R_MDIO_COMMAND);
	} else {
		writel((addr << 5) | devad, base + R_MDIO_COMMAND);
		writel(reg, base + R_MDIO_REGADDR);
		ret = mdio_wait(bus);
		if (ret)
			return ret;
	}
	writel(val, base + R_MDIO_DATA);
	return mdio_wait(bus);
}

static int hcp_mdio_reset(int bus)
{
	if (!hcp_mdio_bus_valid(bus))
		return -EINVAL;

	hcp_mdio_mode[bus] = HCP_MDIO_MODE_NONE;
	return 0;
}

struct ax_mdio_ops mdio = {
	.read	= hcp_mdio_read,
	.write	= hcp_mdio_write,
	.reset	= hcp_mdio_reset,
};

/*
 * PHY power down bits:
 *  0_0.11  Copper Power Down
 *  16_0.2  Copper Power Down
 *  0_1.11  Fiber/SGMII Power Down
 */

void mdio_phy_power_cycle(u8 mac_idx, u8 phy_addr, u8 reg)
{
	mdio_set_phy_powerdown(mac_idx, phy_addr, reg);
	mdelay(100);
	mdio_set_phy_powerup(mac_idx, phy_addr, reg);
}

void mdio_set_phy_powerup(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); // Reg 0_0: Bit 11: 1 Power Down ; 0: Normal Operation
	regval &= ~(1 << 11); //Bit 11: 0 Power Up
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval); // Power Up

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 16); // Reg 16_0: Bit 2: 1 Power Down ; 0: Normal Operation
	regval &= ~(1 << 2); //Bit 2: 0 Power Up
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 16, regval); // Power Up Copper

	mdio_select_page(mac_idx, phy_addr, reg, 1); //select page 1
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); // Reg 0_1: Bit 11: 1 Power Down ; 0: Normal Operation
	regval &= ~(1 << 11); //Bit 11: 0 Power Up
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval); // Power Up Fiber/SGMII

	mdio_select_page(mac_idx, phy_addr, reg, 0); //return page 0
}

void mdio_set_phy_powerdown(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); // Reg 0_0: Bit 11: 1 Power Down ; 0: Normal Operation
	regval |= (1 << 11); //Bit 11: 1 Power Down
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval); // Power Down

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 16); // Reg 16_0: Bit 2: 1 Power Down ; 0: Normal Operation
	regval |= (1 << 2); //Bit 2: 1 Power Down
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 16, regval); // Power Down Copper

	mdio_select_page(mac_idx, phy_addr, reg, 1); //select page 1
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); // Reg 0_1: Bit 11: 1 Power Down ; 0: Normal Operation
	regval |= (1 << 11); //Bit 11: 1 Power Down
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval); // Power Down Fiber/SGMII

	mdio_select_page(mac_idx, phy_addr, reg, 0); //return page 0
}


/*
 * Setup PHY mode. Reg 18_20[2:0]
 * 000 = RGMII (System mode) to Copper
 * 001 = SGMII (System mode) to Copper
 * 010 = RGMII (System mode) to 1000BASE-X
 * 011 = RGMII (System mode) to 100BASE-FX
 * 100 = RGMII (System mode) to SGMII (Media mode)
 */
int mdio_setup_phy_mode(u8 mac_idx, u8 phy_addr, u8 reg)
{
	ulong start;
	int ret = 0;
	int regval;
	mdio_select_page(mac_idx, phy_addr, reg, 18); //select page 18
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 20); //Control Reg
	regval &= ~0x7; // Clear MODE[2:0] bits
	regval |= 0x1; // Set MODE = 001 -> SGMII (System mode) to Copper
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 20, regval);

	// mdelay(100);

	//Must be followed by a software reset to take effect.
	regval = regval | (1 << 15); //Reset
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 20, regval);
	start = get_timer(0);
	while (1) {
		regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 20);
		if (regval < 0) {
			ret = regval;
			break;
		}
		if (!(regval & (1 << 15)))
			break;
		if (get_timer(start) > MDIO_PHY_RESET_TIMEOUT_MS) {
			printf("PHY mode reset timeout\n");
			ret = -ETIMEDOUT;
			break;
		}
		mdelay(1);
	}
	mdio_select_page(mac_idx, phy_addr, reg, 0); //return page 0
	return ret;
}

/*
 * MDIO C22 select page. reg is the page register of the PHY:
 * - Marvell PHY (MARVELL_PHY = 22): Page Address register 22; page 0 gives
 *   access to the IEEE standard registers 0 to 15.
 * - Realtek PHY (REALTEK_PHY = 31): Page Select Register (PAGSR) 31; set it
 *   to 0 or 0xa42 (default) to access the IEEE standard registers 0 to 15.
 */
void mdio_select_page(u8 mac_idx, u8 phy_addr, u8 reg,
		      u8 page)
{
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, reg, page);
	// mdelay(100);
}

/*
 * Setup Copper Control Register
 * Reg 0_0: Bit 8: Full duplex; Bit 6: 1000Mbps; Bit 12: AN enable
 * Bit 9: Restart Copper Auto-Negotiation
 * Bit 6 & 13: Speed Selection
 */
static void mdio_phy_config_pcs(u8 mac_idx, u8 phy_addr, u8 reg,
				bool copper_an)
{
	u32 regval;
	u8 page = 0;
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);

	if (reg == MARVELL_PHY) {
		// Full duplex (bit 8), 1000Mbps
		regval |= (1 << 8) | (1 << 6);

		if (copper_an)
			regval |= (1 << 12);
		else
			// Clear auto-negotiation enable (bit 12)
			regval &= ~(1 << 12); //Disable AN
	} else {
		// Full duplex (bit 8), 1000Mbps
		regval |= (1 << 6) | (1 << 8);
		regval &= ~(1 << 13);

		// Auto-Negotiation enable (bit 12)
		regval |= (1 << 12);
		regval |= (1 << 9);
	}

	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
	// mdelay(10);

	mdio_reset_phy(mac_idx, phy_addr, reg);
	// mdelay(100);

	page = 0;
	mdio_select_page(mac_idx, phy_addr, reg, page);
}

/* Apply external PHY Configuration */
void mdio_phy_config(u8 mac_idx, u8 phy_addr, u8 reg, bool copper_an)
{
	mdio_phy_config_pcs(mac_idx, phy_addr, reg, copper_an);
}

static int mdio_wait_reset_done(u8 mac_idx, u8 phy_addr)
{
	ulong start;
	int regval;

	start = get_timer(0);
	while (1) {
		regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);
		if (regval < 0)
			return regval;
		if (!(regval & (1 << 15)))
			return 0;
		if (get_timer(start) > MDIO_PHY_RESET_TIMEOUT_MS) {
			printf("PHY reset timeout\n");
			return -ETIMEDOUT;
		}
		mdelay(1);
	}
}

/* PHY software reset: Reg 0_0[15], wait until it self-clears */
int mdio_reset_phy(u8 mac_idx, u8 phy_addr, u8 reg)
{
	int regval;

	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); //Control Reg
	regval = regval | (1 << 15); //Reset PHY
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);

	return mdio_wait_reset_done(mac_idx, phy_addr);
}

int mdio_soft_reset_phy(u8 mac_idx, u8 phy_addr, u8 reg)
{
	ulong start;
	u32 regval;

	if (reg == REALTEK_PHY || reg == MARVELL_PHY)
		mdio_select_page(mac_idx, phy_addr, reg, 0);
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval | (1 << 15));

	start = get_timer(0);
	while (ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0) & (1 << 15)) {
		if (get_timer(start) > MDIO_PHY_RESET_TIMEOUT_MS) {
			printf("PHY reset timeout\n");
			return -ETIMEDOUT;
		}
		mdelay(1);
	}
	return 0;
}

/*
 * Enable Auto Negotiation Process
 * Reg 0_1[12]:
 * 1 = Enable Auto-Negotiation Process
 * 0 = Disable Auto-Negotiation Process
 */
void mdio_set_phy_an(u8 mac_idx, u8 phy_addr, u8 reg)
{
	uint16_t regval;
	mdio_select_page(mac_idx, phy_addr, reg, 1); // Page 1
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); // Fiber Control Register (0_1)
	regval |= (1 << 12); //Bit 12: enable AN
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
	mdio_select_page(mac_idx, phy_addr, reg, 0); // Page 0
}

/*
 * Setup the copper Auto Negotiation
 * Bit 12: Auto-Negotiation ; Bit 9: Restart Copper Auto-Negotiation
 */
void mdio_setup_copper_an(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); //Control Reg
	regval = regval | (1 << 12); //12 Auto-Negotiation
	regval = regval | (1 << 9); // 9 Restart Copper Auto-Negotiation
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
}

/* Enable the external PHY loopback: Reg 0_0[14] */
void mdio_enable_exphy_lb(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;
	printf("Config PHY with PCS Loopback\n");
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);

	// Set loopback (bit 14)
	regval |= (1 << 14);

	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
	// mdelay(100);
}

/*
 * Disable the external PHY loopback (Realtek and Marvell)
 * Page 0 - Address 0x0, Bit 14: 1 - enable PCS LB, 0 - disable PCS LB
 */
void mdio_disable_exphy_lb(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);

	// De-assert loopback (bit 14)
	regval &= ~(1 << 14);

	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
	mdelay(100);
}

/*
 * PHY <=> Copper | Linkup Status Check.
 * Reg 1_0
 * Check: Bit 5: Auto-Negotiation process && Bit 2: Copper Link
 */
int mdio_wait_copper_linkup(u8 mac_idx, u8 phy_addr,
				  u8 reg)
{
	int count = 500;
	uint16_t regval;
	int status = 0;

	mdio_select_page(mac_idx, phy_addr, reg, 0); // Page 0
	do {
		regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 1); //Copper Status Register
		// Bit 5: Auto-Negotiation process complete && Bit 2: Copper Link
		if ((regval & (1 << 5)) && (regval & (1 << 2))) {
			status = 1;
			break;
		}
		mdelay(10);
	} while (--count);

	mdio_select_page(mac_idx, phy_addr, reg, 0); // Page 0
	return status; // Timeout
}

void mdio_set_advertise_1000base_t_full_duplex(u8 mac_idx,
					       u8 phy_addr)
{
	u32 regval;
	mdio_select_page(mac_idx, phy_addr, MARVELL_PHY, 0); //select page 0
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0); //Control Reg
	regval = regval | (1 << 15); //Reset PHY
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
}

/*
 * Enable bypass AN for the Marvell PHY
 * Serial Interface Auto-Negotiation bypass
 * Reg 26_1[6]
 */
void mdio_set_sgmii_an_bypass_mode(u8 mac_idx, u8 phy_addr)
{
	uint16_t regval;
	mdio_select_page(mac_idx, phy_addr, MARVELL_PHY, 1); // Page 1
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 26); // Fiber Specific Control Register 2
	regval |= (1 << 6); //Bit 6: enable bypass
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 26, regval);
	mdio_select_page(mac_idx, phy_addr, MARVELL_PHY, 0); // Page 0
}

/*
 * SGMII <=> Marvell PHY Linkup Status Check.
 * Reg 17_1
 * Bit 5: Sync status && Bit 10: Link (real time) && Bit 11: Speed and Duplex Resolved
 */
static inline int mdio_wait_sgmii_link_up_from_marvell_phy(u8 mac_idx,
						   u8 phy_addr)
{
	int count = 20;
	uint16_t regval;
	int status = 0;

	mdio_select_page(mac_idx, phy_addr, MARVELL_PHY, 1); // Page 1

	do {
		regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 17); // Fiber Specific Status Register
		// Bit 5: Sync status && Bit 10: Link (real time) && Bit 11: Speed and Duplex Resolved
		if ((regval & (1 << 5)) && (regval & (1 << 10)) &&
		    (regval & (1 << 11))) {
			status = 1;
			printf("PHY STATUS!: 0x%x\n", regval);
			break;
		}
		mdelay(50);
	} while (--count);

	mdio_select_page(mac_idx, phy_addr, MARVELL_PHY, 0); // Page 0
	return status; // Timeout
}

/*
 * Page 6, reg 18: set bit 3 to enable the stub loopback. Bit 4 is set too:
 * it resets the CRC error counter (self-clearing).
 */
void mdio_set_stub_lb(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;
	mdio_select_page(mac_idx, phy_addr, reg, 6); //select page 6
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 18); // Page 6, Register 18
	regval |= (1 << 4); //Reset CRC Counter
	regval |= (1 << 3); //Enable Stub Test
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 18, regval);
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0
}

/*
 * Page 6, reg 18: clear bit 3 to disable the stub loopback, then reset the
 * PHY before the next loopback test.
 */
void mdio_disable_stub_lb(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;
	mdio_select_page(mac_idx, phy_addr, reg, 6); //select page 6
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 18); // Page 6, Register 18
	regval &= ~(1 << 3); //Disable Stub Test
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 18, regval);
	mdio_select_page(mac_idx, phy_addr, reg, 0); //select page 0

	mdio_reset_phy(mac_idx, phy_addr, reg);
	mdelay(10);
}

void realtek_conf(u8 mac_idx, int phy_addr)
{
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, 0x8000);  
    mdio_wait_reset_done(mac_idx, phy_addr);
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x1f, 0xd08);  
    // ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x11, 0xc);  
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x15, 0x11);  
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x1f, 0x0);  
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x1f, 0xd04);  
    // ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x10, 0x617f);
 
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x1f, 0x0);
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x9, 0x300);
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x0, 0x1240);
}
void mdio_rmii_enable_mii_loopback(u8 mac_idx, u8 phy_addr)
{
	u16 regval;

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x19);
	regval &= ~((1 << 15) | (1 << 14));
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x19, regval);

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);
	regval |= (1 << 14) | (1 << 13);
	regval &= ~(1 << 12);
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
}
void mdio_rmii_disable_mii_loopback(u8 mac_idx, u8 phy_addr)
{
	u16 regval;

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);
	regval &= ~(1 << 14);
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);

	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x19);
	regval |= (1 << 15);
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0x19, regval);
}
void mdio_disable_realtek_phy_autoneg(u8 mac_idx, u8 phy_addr,
					     u8 reg)
{
	u32 regval;
	//Select page 0
	mdio_select_page(mac_idx, phy_addr, reg, 0);
	// Read value of Address 0x00
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0);
	regval &= ~(1 << 12);

	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 0, regval);
}

u32 wait_auto_neg_comple(u8 mac_idx, u8 phyaddr,
				     u8 reg)
{
	mdio_select_page(mac_idx, phyaddr, reg, 0);
	u32 regval, auto_neo_complete;
	u32 count = 8000;

	do {
		regval = ax_mdio_read(mac_idx, phyaddr, MDIO_DEVAD_NONE, 1);
		auto_neo_complete = (regval >> 5) & 0x1;
		mdelay(1);
	} while (!(auto_neo_complete) && --count);

	if (count <= 0) {
		printf("Auto-Negotiation External PHY Fail\n");

	} else {
		printf("Auto-Negotiation External PHY Complete\n");
	}	

	return (count > 0) ? 1 : 0;
}

/* Re-init the external PHY for the test mode in opt */
int eth_init_exPhy(u8 mac_idx, u8 phyaddr, eth_test_options opt,
			 u8 reg)
{
	int status = 0;

	//Reset PHY
	status = mdio_reset_phy(mac_idx, phyaddr, reg);
	if (status < 0)
		return status;

	//Setup PHY mode: SGMII (System mode) to Copper
	if (opt.exPhy_mode == ENA_EX_PHY_MODE) {
		status = mdio_setup_phy_mode(mac_idx, phyaddr, reg);
		if (status < 0)
			return status;
	}

	// Setup bypass AN for PHY
	if (opt.exPhy_an_bypass == ENA_EX_PHY_AN_BYBASS) {
		mdio_set_sgmii_an_bypass_mode(mac_idx, phyaddr);
	}

	//Advertise 1000base_t and setup AN for copper
	if (opt.eth_run_test_ops == EXTERNAL_PHY_RJ45_LOOPBACK ||
	    opt.eth_run_test_ops == EXTERNAL_PHY_COPPER) {
		if (reg == MARVELL_PHY)
			mdio_set_advertise_1000base_t_full_duplex(mac_idx,
								  phyaddr);
		mdio_setup_copper_an(mac_idx, phyaddr, reg);
	}

	mdio_phy_config(mac_idx, phyaddr, reg,
			opt.eth_run_test_ops == EXTERNAL_PHY_RJ45_LOOPBACK ||
			opt.eth_run_test_ops == EXTERNAL_PHY_COPPER);

	if (reg == REALTEK_PHY)
		realtek_conf(mac_idx, phyaddr);

	if (opt.eth_run_test_ops == EXTERNAL_PHY_RJ45_LOOPBACK) {
		mdio_set_stub_lb(mac_idx, phyaddr, reg);
		status = mdio_wait_copper_linkup(mac_idx, phyaddr, reg);
		if (status == 1) {
			printf("Copper - Link Up!\n");
		} else {
			printf("Copper - Link Down!\n");
		}
	} else if (opt.eth_run_test_ops == EXTERNAL_PHY_COPPER) {
		status = mdio_wait_copper_linkup(mac_idx, phyaddr, reg);
		printf("Copper - Link %s!\n", status == 1 ? "Up" : "Down");
	} else if (opt.eth_run_test_ops == EXTERNAL_PHY_LOOPBACK) {
		mdio_enable_exphy_lb(mac_idx, phyaddr, reg);
	}

	// Setup bypass AN for PHY
	if (opt.exPhy_an_bypass == ENA_EX_PHY_AN_BYBASS) {
		mdio_set_phy_an(mac_idx, phyaddr, reg);
	}

	return status;
}

/*
 * T-Unit software reset.
 * 31.F001[13] - 0: normal; 1: reset
 */
static int xgmii_c45_wait_clear(u32 phyaddr, u32 dev_addr, u32 reg_addr,
				u32 bit)
{
	ulong start = get_timer(0);

	while (ax_mdio_read(0, phyaddr, dev_addr, reg_addr) &
	       bit) {
		if (get_timer(start) > XGMII_PHY_RESET_TIMEOUT_MS) {
			printf("PHY reset timeout: %d.%04x\n", dev_addr,
			       reg_addr);
			return -ETIMEDOUT;
		}
		mdelay(100);
	}
	return 0;
}

int eth_xgmii_TUNIT_sw_reset(u32 phyaddr)
{
	u32 reg_val = 0;

	reg_val = ax_mdio_read(0, phyaddr, 31, 0xF001);
	/* Bit 13: software reset the T Unit */
	reg_val |= (1 << 13);
	ax_mdio_write(0, phyaddr, 31, 0xF001, reg_val);
	if (xgmii_c45_wait_clear(phyaddr, 31, 0xF001, 1 << 13))
		return -ETIMEDOUT;
	printf("Done SW Reset T Unit\n");
	return 0;
}
/*
 * Copper software reset.
 * PMA/PMD - 1.0000[15] - 0: normal; 1: reset
 * PCS     - 3.0000[15] - 0: normal; 1: reset
 */
int eth_xgmii_copper_sw_reset(u32 phyaddr)
{
	u32 reg_val = 0;

	reg_val = ax_mdio_read(0, phyaddr, 1, 0x0000);
	/* Bit 15: PMA/PMD software reset */
	reg_val |= (1 << 15);
	ax_mdio_write(0, phyaddr, 1, 0x0000, reg_val);
	if (xgmii_c45_wait_clear(phyaddr, 1, 0x0000, 1 << 15))
		return -ETIMEDOUT;
	printf("Done PMA/PMD SW Reset Copper\n");

	/* Bit 15: PCS software reset */
	reg_val = ax_mdio_read(0, phyaddr, 3, 0x0000);
	reg_val |= (1 << 15);
	ax_mdio_write(0, phyaddr, 3, 0x0000, reg_val);
	if (xgmii_c45_wait_clear(phyaddr, 3, 0x0000, 1 << 15))
		return -ETIMEDOUT;
	printf("Done PCS SW Reset Copper\n");
	return 0;
}
void xgmii_enable_phy_loopback(u8 mac_idx, u32 phyaddr)
{
	u32 reg_val = 0;
	reg_val = ax_mdio_read(mac_idx, phyaddr, 0x3, 0x0); //Default 0xA040
	reg_val |= (1 << 14); //Enable PHY Loopback
	ax_mdio_write(mac_idx, phyaddr, 0x3, 0x0, reg_val); //Val 0xE040
	printf("LB Setting");
	mdelay(1000);
	reg_val = ax_mdio_read(mac_idx, phyaddr, 3, 0x0000);
}
void xgmii_disable_phy_loopback(u8 mac_idx, u32 phyaddr)
{
	u32 reg_val;

	reg_val = ax_mdio_read(mac_idx, phyaddr, 3, 0x0000);
	reg_val &= ~(1 << 14);
	ax_mdio_write(mac_idx, phyaddr, 3, 0x0000, reg_val);
}
void mdio_phy_88e1512_packet_64bytes_gen(uint8_t mac_idx, uint8_t phy_addr, uint8_t reg){
    mdio_select_page(mac_idx, phy_addr, reg, 6); //select page 6

    /* Gap between packets of the PHY packet generator (copper) */
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 19, 0x0C);  // IPG = 12 byte

    /* CRC counter reset */
    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 18, 0x10);      // Reg 18, bit 4 = 1
    mdelay(100);

    // Config Packet Generator:
    uint16_t pg_ctrl =
        (ETH_PACKET_CRC_ERROR << 8) |  // burst = 1 packet
        (0 << 7)    |  // Trigger send  (0: start)
        (0 << 6)    |  // no self-clear
        (1 << 4)    |  // Enable CRC checker
        (1 << 3)    |  // Enable PG
        (1 << 2)    |  // Payload pseudo-random
        //(1 << 1)    |  // Packet length: 64 bytes | 1518 bytes
        (1 << 0);      // TX Packet with CRC Error

    ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 16, pg_ctrl);  // start send packet
    mdio_select_page(mac_idx, phy_addr, reg, 0); //return page 0
}

/* Disable the 88E1512 packet generator (page 6 reg 16) */
void mdio_phy_88e1512_packet_gen_stop(u8 mac_idx, u8 phy_addr, u8 reg)
{
	mdio_select_page(mac_idx, phy_addr, reg, 6); //select page 6
	ax_mdio_write(mac_idx, phy_addr, MDIO_DEVAD_NONE, 16, 0);
	mdio_select_page(mac_idx, phy_addr, reg, 0); //return page 0
}

/* Debug: 88E1512 CRC checker, page 18 reg 17: [15:8] = pkt, [7:0] = crc err */
void mdio_check_packet_gen_result(u8 mac_idx, u8 phy_addr, u8 reg)
{
	u32 regval;

	mdio_select_page(mac_idx, phy_addr, reg, 18); //select page 18
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 17);
	printf("PHY - CRC Checker: %x\n", regval);
	printf("PHY - RX Packet: %x\n", (regval >> 8) & 0xFF);
	printf("PHY - CRC Error: %x\n", regval & 0xFF);
	regval = ax_mdio_read(mac_idx, phy_addr, MDIO_DEVAD_NONE, 18);
	printf("reg18:%x\n", regval);
	mdio_select_page(mac_idx, phy_addr, reg, 0); //return page 0
}

struct eth_mdio_cfg {
	bool valid;
	enum ax_eth_speed speed;
	int mode;
	u8 phy_addr;
	u8 phy_type;
	int link;
};

static struct eth_mdio_cfg eth_mdio_state[GMII_PORT_COUNT + 1];

static struct eth_mdio_cfg *eth_mdio_get(u8 mac_idx)
{
	return mac_idx <= GMII_PORT_COUNT ? &eth_mdio_state[mac_idx] : NULL;
}

static const char *eth_mdio_if_name(enum ax_eth_speed speed)
{
	switch (speed) {
	case AX_ETH_10G:
		return "XGMII";
	case AX_ETH_100M:
		return "RMII";
	default:
		return "SGMII";
	}
}

int eth_mdio_phy_init(u8 mac_idx, enum ax_eth_speed speed, int mode)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);
	const struct ax_phy_desc *desc;
	eth_test_options opt = { mode, DIS_EX_PHY_AN_BYBASS, ENA_EX_PHY_MODE };

	if (!cfg)
		return -EINVAL;

	memset(cfg, 0, sizeof(*cfg));
	cfg->speed = speed;
	cfg->mode = mode;
	cfg->phy_addr = INVALID_MAC_IDX;
	cfg->phy_type = UNKNOWNED_PHY;

	desc = ax_phy_probe(mac_idx, speed, &cfg->phy_addr);
	if (!desc) {
		printf("%s PHY not found\n", eth_mdio_if_name(speed));
		return -ENODEV;
	}

	switch (speed) {
	case AX_ETH_10G:
		if (eth_xgmii_TUNIT_sw_reset(cfg->phy_addr) ||
		    eth_xgmii_copper_sw_reset(cfg->phy_addr)) {
			printf("XGMII PHY reset failed\n");
			return -ETIMEDOUT;
		}
		xgmii_enable_phy_loopback(mac_idx, cfg->phy_addr);
		cfg->valid = true;
		return 1;
	case AX_ETH_100M:
		mdio_rmii_enable_mii_loopback(mac_idx, cfg->phy_addr);
		mdelay(1000);
		cfg->valid = true;
		return 1;
	case AX_ETH_1G:
		cfg->phy_type = desc->phy_type;
		cfg->valid = true;
		cfg->link = eth_init_exPhy(mac_idx, cfg->phy_addr, opt,
					   cfg->phy_type);
		return cfg->link;
	default:
		return -EINVAL;
	}
}

int eth_mdio_phy_up(u8 mac_idx)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);

	if (!cfg)
		return -EINVAL;
	if (cfg->speed != AX_ETH_1G)
		return 0;
	if (cfg->phy_type == UNKNOWNED_PHY)
		return -ENODEV;

	if ((cfg->mode == EXTERNAL_PHY_RJ45_LOOPBACK ||
	     cfg->mode == EXTERNAL_PHY_COPPER) && cfg->link != 1) {
		printf("External PHY copper link down: %d\n", cfg->link);
		return -ENOLINK;
	}

	if (cfg->mode != EXTERNAL_PHY_COPPER &&
	    (cfg->phy_type == REALTEK_PHY ||
	     cfg->mode == EXTERNAL_PHY_RJ45_LOOPBACK) &&
	    wait_auto_neg_comple(mac_idx, cfg->phy_addr, cfg->phy_type) != 1)
		return -ENOLINK;

	return 0;
}

int eth_mdio_phy_deinit(u8 mac_idx)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);
	int ret;

	if (!cfg || !cfg->valid)
		return 0;

	switch (cfg->speed) {
	case AX_ETH_10G:
		xgmii_disable_phy_loopback(mac_idx, cfg->phy_addr);
		ret = eth_xgmii_copper_sw_reset(cfg->phy_addr);
		break;
	case AX_ETH_100M:
		mdio_rmii_disable_mii_loopback(mac_idx, cfg->phy_addr);
		ret = mdio_soft_reset_phy(mac_idx, cfg->phy_addr,
					  UNKNOWNED_PHY);
		break;
	case AX_ETH_1G:
		if (cfg->mode == EXTERNAL_PHY_RJ45_LOOPBACK) {
			mdio_disable_stub_lb(mac_idx, cfg->phy_addr,
					     cfg->phy_type);
		} else if (cfg->mode == EXTERNAL_PHY_LOOPBACK) {
			mdio_disable_exphy_lb(mac_idx, cfg->phy_addr,
					      cfg->phy_type);
			if (cfg->phy_type == MARVELL_PHY)
				mdio_setup_copper_an(mac_idx, cfg->phy_addr,
						     cfg->phy_type);
		}
		ret = mdio_soft_reset_phy(mac_idx, cfg->phy_addr,
					  cfg->phy_type);
		break;
	default:
		ret = -EINVAL;
		break;
	}
	cfg->valid = false;
	return ret;
}

u8 eth_mdio_phy_addr(u8 mac_idx)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);

	return cfg ? cfg->phy_addr : INVALID_MAC_IDX;
}

u8 eth_mdio_phy_type(u8 mac_idx)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);

	return cfg ? cfg->phy_type : UNKNOWNED_PHY;
}

void eth_mdio_phy_an(u8 mac_idx, bool on)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);

	if (!cfg)
		return;
	if (on)
		mdio_setup_copper_an(mac_idx, cfg->phy_addr, cfg->phy_type);
	else
		mdio_disable_realtek_phy_autoneg(mac_idx, cfg->phy_addr,
						 cfg->phy_type);
}

u32 eth_mdio_phy_wait_an(u8 mac_idx)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);

	if (!cfg)
		return 0;
	return wait_auto_neg_comple(mac_idx, cfg->phy_addr, cfg->phy_type);
}

void eth_mdio_phy_pkt_gen(u8 mac_idx)
{
	struct eth_mdio_cfg *cfg = eth_mdio_get(mac_idx);

	if (!cfg)
		return;
	mdio_phy_88e1512_packet_64bytes_gen(mac_idx, cfg->phy_addr,
					    cfg->phy_type);
}

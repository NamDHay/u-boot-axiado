/* SPDX-License-Identifier: GPL-2.0+ */
#ifndef __ETH_MDIO_H__
#define __ETH_MDIO_H__
#include <asm/io.h>
#include <stdio.h>
#include <stdint.h>
#include <linux/types.h>
#include <linux/delay.h>
#include "../shim/eth_reg.h"
#include "../shim/mac_define.h"
#include "../eth_common_api/eth_common_api.h"
#include "../../../mdio/ax_mdio.h"
#include "eth_phy_table.h"

#define INVALID_MAC_IDX 0xFF
#define XGMII_PHY_RESET_TIMEOUT_MS	2000
#define MDIO_PHY_RESET_TIMEOUT_MS	500

#define DP83822_PHY_ID1		0x2000
#define DP83822_PHY_ID2		0xa240
#define DP83822_PHY_ID2_MASK	0xfff0

/* --- MDIO Phy Power Cycle --- */
void mdio_phy_power_cycle(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_set_phy_powerup(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_set_phy_powerdown(u8 mac_idx, u8 phy_addr, u8 reg);

/* --- Common PHY discovery and config --- */
int mdio_setup_phy_mode(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_select_page(u8 mac_idx, u8 phy_addr, u8 reg,
		      u8 page);
void mdio_phy_config(u8 mac_idx, u8 phy_addr, u8 reg, bool copper_an);
int mdio_reset_phy(u8 mac_idx, u8 phy_addr, u8 reg);
int mdio_soft_reset_phy(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_set_phy_an(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_setup_copper_an(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_enable_exphy_lb(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_disable_exphy_lb(u8 mac_idx, u8 phy_addr, u8 reg);
int mdio_wait_copper_linkup(u8 mac_idx, u8 phy_addr, u8 reg);

/* --- Marvell PHY configuration --- */
void mdio_set_advertise_1000base_t_full_duplex(u8 mac_idx,
					       u8 phy_addr);
void mdio_set_sgmii_an_bypass_mode(u8 mac_idx, u8 phy_addr);

/* --- Stub loopback + PG --- */
void mdio_disable_stub_lb(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_set_stub_lb(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_phy_88e1512_packet_64bytes_gen(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_phy_88e1512_packet_gen_stop(u8 mac_idx, u8 phy_addr, u8 reg);
void mdio_check_packet_gen_result(u8 mac_idx, u8 phy_addr, u8 reg);

void realtek_conf(u8 mac_idx, int phy_addr);

/* --- Realtek PHY auto-neg enable/disable (SGMII bit-12) + AN wait --- */
void mdio_rmii_enable_mii_loopback(u8 mac_idx, u8 phy_addr);
void mdio_rmii_disable_mii_loopback(u8 mac_idx, u8 phy_addr);
void mdio_disable_realtek_phy_autoneg(u8 mac_idx, u8 phy_addr,
				     u8 reg);
uint32_t wait_auto_neg_comple(u8 mac_idx, u8 phyaddr,
				     u8 reg);

/* --- Eth re-init the exPHY (top-level policy driver) --- */
int eth_init_exPhy(u8 mac_idx, u8 phyaddr, eth_test_options opt,
		    u8 reg);

/* --- XGMII (10G) Clause-45 PHY bring-up (SW reset / FW revision / loopback) --- */
int eth_xgmii_TUNIT_sw_reset(u32 phyaddr);
int eth_xgmii_copper_sw_reset(u32 phyaddr);
void xgmii_enable_phy_loopback(u8 mac_idx, u32 phyaddr);
void xgmii_disable_phy_loopback(u8 mac_idx, u32 phyaddr);

int eth_mdio_phy_init(u8 mac_idx, enum ax_eth_speed speed, int mode);
int eth_mdio_phy_up(u8 mac_idx);
int eth_mdio_phy_deinit(u8 mac_idx);
u8 eth_mdio_phy_addr(u8 mac_idx);
u8 eth_mdio_phy_type(u8 mac_idx);
void eth_mdio_phy_an(u8 mac_idx, bool on);
u32 eth_mdio_phy_wait_an(u8 mac_idx);
void eth_mdio_phy_pkt_gen(u8 mac_idx);
#endif

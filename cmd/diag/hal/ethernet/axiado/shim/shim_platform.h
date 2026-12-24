/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * shim_platform.h - platform driver definitions for the Axiado SHIM driver.
 * Contains memory structures, register offsets, and function prototypes.
 *
 * Copyright (c) 2022-2026 Axiado Corporation
 */

#ifndef _SHIM_PLATFORM_H_
#define _SHIM_PLATFORM_H_

#include <linux/types.h>
#include "axiado_hcp.h"
#include "mac_config.h"
#include "phy_interrupt.h"
#include "shim_common.h"

/* SHIM Register Offsets */
#define GMII_PORT_CONTROL_OFFSET 	        0x4
#define SYNC_STATUS             0
#define AUTO_NEG_COMPLETE       1

#define MON_SYNC_STATUS             16
#define MON_AUTO_NEG_COMPLETE       17

/* RX Packet Statistics */
#define SHIM_RX_PKTS 0x060
#define SHIM_RX_GOOD_PKTS 0x080
#define SHIM_RX_BAD_PKTS 0x0a0

/* MAC RX Statistics */
#define SHIM_MAC_RX_GOOD 0x120
#define SHIM_MAC_RX_CRC_ERR 0x128
#define SHIM_MAC_RX_IF_IN_ERR 0x138
#define SHIM_MAC_RX_DROP 0x158
#define SHIM_MAC_RX_TOTAL 0x160
#define SHIM_MAC_RX_UNDER_SZ_ERR 0x168
#define SHIM_MAC_RX_OVR_SZ_ERR 0x1a8
#define SHIM_MAC_RX_JABBER_ERR 0x1b0
#define SHIM_MAC_RX_FRAG_ERR 0x1b8

/* MAC TX Statistics */
#define SHIM_MAC_TX_GOOD 0x220
#define SHIM_MAC_TX_CRC_ERR 0x228
#define SHIM_MAC_TX_IF_OUT_ERR 0x238
#define SHIM_MAC_TX_DROP 0x258
#define SHIM_MAC_TX_TOTAL 0x260

/* Timeouts and Delays */
#define STANDARD_DELAY_MS 10
#define PLATFORM_INIT_DELAY_MS 100
#define PHY_INIT_DELAY_US 100

extern struct axiado_hcp *hcp;

int shim_subsystem_init(struct axiado_hcp *dev);

int shim_register_mac_interrupts(u8 mac);

/* SHIM Memory Accessors */
void __iomem *shim_get_virt_base_addr(void);

/* Main SHIM Register Accessors */
u32 shim_read_word(u32 offset);
void shim_write_word(u32 offset, u32 value_in);

/* ETH_PHY CSR Register Accessors */
void shim_sgmii_set_an(u8 mac_idx, bool on);
u32 shim_read_phy_word(u32 offset);
void shim_write_phy_word(u32 offset, u32 value_in);

/* RXAUI wrappers */
void rxaui_write_phy_word(u32 offset, u32 value_in);
u32 rxaui_read_phy_word(u32 offset);

/* EIP wrappers */
u32 eip_read_word(u32 offset);
void eip_write_word(u32 offset, u32 value_in);

#endif /* _SHIM_PLATFORM_H_ */

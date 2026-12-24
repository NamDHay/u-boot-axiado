/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */
#ifndef __AX_HCP_H
#define __AX_HCP_H
#include "ax_net.h"
#include "ax_phy.h"
#include "shim_common.h"

/* Total number of MAXs supported */
#define MAX_MAC_CNT     5
#define MAX_10G_APPID   5

/* MDIO bus of the HCP shim (registered in shim_subsystem_init); PHY addr = port */
#define AX_HCP_MDIO_BUS     0

/*
 * RMII MACs (1, 2) have a DP83822 each. MAC n gets its own MDIO bus n, with
 * the PHY at the real MDIO address AX_HCP_RMII_PHY_ADDR on that MAC's MDIO.
 */
#define AX_HCP_RMII_MAC_MIN     1
#define AX_HCP_RMII_MAC_MAX     2
#define AX_HCP_RMII_PHY_ADDR    0x17
#define AX_HCP_RMII_MDIO_BUS(mac)   (mac)

/* Base offset for 5 MACs, base is shim_base_addr */
#define MAC_BASE_x_OFFSET   0x400
#define HCP_TIMEOUT_RETRY   1000
#define HCP_RX_TIMEOUT_MS   10
#define SGMII_CSR_OFFSET    0x4

#define RXAUI_BASE          0x40000

#define EIP_IRQ_NUM             32
#define EIP_RING_0_IRQ_NUM      33
#define EIP_RING_1_IRQ_NUM      34
#define EIP_RING_2_IRQ_NUM      35
#define EIP_RING_3_IRQ_NUM      36

#define XGMII_IRQ_NUM           37
#define GMII0_IRQ_NUM           38
#define GMII1_IRQ_NUM           39
#define GMII2_IRQ_NUM           40
#define GMII3_IRQ_NUM           41

/* EIP-197 ring interfaces (used by both HCP and EIP subsystems) */
#ifdef CONFIG_AXIADO_AX3005
#define RING_INTERFACE_CNT 12
#define EIP_RING_4_IRQ_NUM      262
#define EIP_RING_5_IRQ_NUM      263
#define EIP_RING_6_IRQ_NUM      264
#define EIP_RING_7_IRQ_NUM      265
#define EIP_RING_8_IRQ_NUM      266
#define EIP_RING_9_IRQ_NUM      267
#define EIP_RING_10_IRQ_NUM     268
#define EIP_RING_11_IRQ_NUM     269
#else
#define RING_INTERFACE_CNT 4
#endif

extern const struct ax_eth_driver axiado_hcp_driver;

struct axiado_hcp {
    void __iomem *shim;
    void __iomem *phys;
    void __iomem *eip;

    struct mac_phy mac_cfg[MAX_MAC_CNT];

	u32 eip197_clk;

	int eip197_irq;
	int ring_irqs[RING_INTERFACE_CNT];
};

#endif /* __AX_HCP_H */

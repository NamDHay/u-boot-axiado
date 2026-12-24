/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Synopsys DesignWare Ethernet QoS registers, from drivers/net/dwc_eth_qos.h
 * Copyright 2022 NXP
 */
#ifndef __DWC_EQOS_REGS_H
#define __DWC_EQOS_REGS_H

#include <linux/bitops.h>
#include <linux/types.h>
#include <asm/cache.h>

#define EQOS_MAC_REGS_BASE 0x000
struct eqos_mac_regs {
	u32 configuration;			/* 0x000 */
	u32 ext_configuration;			/* 0x004 */
	u32 packet_filter;			/* 0x008 */
	u32 watchdog_timeout;			/* 0x00c */
	u32 unused_010[(0x070 - 0x010) / 4];	/* 0x010 */
	u32 q0_tx_flow_ctrl;			/* 0x070 */
	u32 unused_074[(0x090 - 0x074) / 4];	/* 0x074 */
	u32 rx_flow_ctrl;			/* 0x090 */
	u32 rxq_ctrl4;				/* 0x094 */
	u32 txq_prty_map0;			/* 0x098 */
	u32 txq_prty_map1;			/* 0x09c */
	u32 rxq_ctrl0;				/* 0x0a0 */
	u32 rxq_ctrl1;				/* 0x0a4 */
	u32 rxq_ctrl2;				/* 0x0a8 */
	u32 rxq_ctrl3;				/* 0x0ac */
	u32 unused_0b0[(0x0dc - 0x0b0) / 4];	/* 0x0b0 */
	u32 us_tic_counter;			/* 0x0dc */
	u32 unused_0e0[(0x110 - 0x0e0) / 4];	/* 0x0e0 */
	u32 version;				/* 0x110 */
	u32 debug;				/* 0x114 */
	u32 unused_118;				/* 0x118 */
	u32 hw_feature0;			/* 0x11c */
	u32 hw_feature1;			/* 0x120 */
	u32 hw_feature2;			/* 0x124 */
	u32 hw_feature3;			/* 0x128 */
	u32 unused_12c[(0x200 - 0x12c) / 4];	/* 0x12c */
	u32 mdio_address;			/* 0x200 */
	u32 mdio_data;				/* 0x204 */
	u32 unused_208[(0x300 - 0x208) / 4];	/* 0x208 */
	u32 address0_high;			/* 0x300 */
	u32 address0_low;			/* 0x304 */
};

#define EQOS_MAC_CONFIGURATION_GPSLCE		BIT(23)
#define EQOS_MAC_CONFIGURATION_CST		BIT(21)
#define EQOS_MAC_CONFIGURATION_ACS		BIT(20)
#define EQOS_MAC_CONFIGURATION_WD		BIT(19)
#define EQOS_MAC_CONFIGURATION_JD		BIT(17)
#define EQOS_MAC_CONFIGURATION_JE		BIT(16)
#define EQOS_MAC_CONFIGURATION_PS		BIT(15)
#define EQOS_MAC_CONFIGURATION_FES		BIT(14)
#define EQOS_MAC_CONFIGURATION_DM		BIT(13)
#define EQOS_MAC_CONFIGURATION_TE		BIT(1)
#define EQOS_MAC_CONFIGURATION_RE		BIT(0)

#define EQOS_MAC_PACKET_FILTER_PR		BIT(0)

#define EQOS_MAC_Q0_TX_FLOW_CTRL_PT_MASK	GENMASK(31, 16)
#define EQOS_MAC_Q0_TX_FLOW_CTRL_TFE		BIT(1)
#define EQOS_MAC_RX_FLOW_CTRL_RFE		BIT(0)
#define EQOS_MAC_TXQ_PRTY_MAP0_PSTQ0_MASK	GENMASK(7, 0)

#define EQOS_MAC_RXQ_CTRL0_RXQ0EN_MASK		GENMASK(1, 0)
#define EQOS_MAC_RXQ_CTRL0_RXQ0EN_ENABLED_DCB	2
#define EQOS_MAC_RXQ_CTRL1_MCBCQEN		BIT(20)
#define EQOS_MAC_RXQ_CTRL2_PSRQ0_MASK		GENMASK(7, 0)

#define EQOS_MAC_HW_FEATURE1_TXFIFOSIZE_MASK	GENMASK(10, 6)
#define EQOS_MAC_HW_FEATURE1_RXFIFOSIZE_MASK	GENMASK(4, 0)

#define EQOS_MAC_MDIO_ADDRESS_PA_MASK		GENMASK(25, 21)
#define EQOS_MAC_MDIO_ADDRESS_RDA_MASK		GENMASK(20, 16)
#define EQOS_MAC_MDIO_ADDRESS_CR_MASK		GENMASK(11, 8)
#define EQOS_MAC_MDIO_ADDRESS_CR_60_100		0
#define EQOS_MAC_MDIO_ADDRESS_CR_100_150	1
#define EQOS_MAC_MDIO_ADDRESS_CR_20_35		2
#define EQOS_MAC_MDIO_ADDRESS_CR_35_60		3
#define EQOS_MAC_MDIO_ADDRESS_CR_150_250	4
#define EQOS_MAC_MDIO_ADDRESS_CR_250_300	5
#define EQOS_MAC_MDIO_ADDRESS_CR_300_500	6
#define EQOS_MAC_MDIO_ADDRESS_CR_500_800	7
#define EQOS_MAC_MDIO_ADDRESS_SKAP		BIT(4)
#define EQOS_MAC_MDIO_ADDRESS_GOC_MASK		GENMASK(3, 2)
#define EQOS_MAC_MDIO_ADDRESS_GOC_READ		3
#define EQOS_MAC_MDIO_ADDRESS_GOC_WRITE		1
#define EQOS_MAC_MDIO_ADDRESS_C45E		BIT(1)
#define EQOS_MAC_MDIO_ADDRESS_GB		BIT(0)

#define EQOS_MAC_MDIO_DATA_RA_MASK		GENMASK(31, 16)
#define EQOS_MAC_MDIO_DATA_GD_MASK		GENMASK(15, 0)

#define EQOS_MTL_REGS_BASE 0xd00
struct eqos_mtl_regs {
	u32 txq0_operation_mode;		/* 0xd00 */
	u32 unused_d04;				/* 0xd04 */
	u32 txq0_debug;				/* 0xd08 */
	u32 unused_d0c[(0xd18 - 0xd0c) / 4];	/* 0xd0c */
	u32 txq0_quantum_weight;		/* 0xd18 */
	u32 unused_d1c[(0xd30 - 0xd1c) / 4];	/* 0xd1c */
	u32 rxq0_operation_mode;		/* 0xd30 */
	u32 unused_d34;				/* 0xd34 */
	u32 rxq0_debug;				/* 0xd38 */
};

#define EQOS_MTL_TXQ0_OPERATION_MODE_TQS_MASK	GENMASK(24, 16)
#define EQOS_MTL_TXQ0_OPERATION_MODE_TXQEN_MASK	GENMASK(3, 2)
#define EQOS_MTL_TXQ0_OPERATION_MODE_TXQEN_ENABLED	2
#define EQOS_MTL_TXQ0_OPERATION_MODE_TSF	BIT(1)
#define EQOS_MTL_TXQ0_OPERATION_MODE_FTQ	BIT(0)

#define EQOS_MTL_TXQ0_DEBUG_TXQSTS		BIT(4)
#define EQOS_MTL_TXQ0_DEBUG_TRCSTS_MASK		GENMASK(2, 1)

#define EQOS_MTL_RXQ0_OPERATION_MODE_RQS_MASK	GENMASK(29, 20)
#define EQOS_MTL_RXQ0_OPERATION_MODE_RFD_MASK	GENMASK(19, 14)
#define EQOS_MTL_RXQ0_OPERATION_MODE_RFA_MASK	GENMASK(13, 8)
#define EQOS_MTL_RXQ0_OPERATION_MODE_EHFC	BIT(7)
#define EQOS_MTL_RXQ0_OPERATION_MODE_RSF	BIT(5)

#define EQOS_MTL_RXQ0_DEBUG_PRXQ_MASK		GENMASK(30, 16)
#define EQOS_MTL_RXQ0_DEBUG_RXQSTS_MASK		GENMASK(5, 4)

#define EQOS_DMA_REGS_BASE 0x1000
struct eqos_dma_regs {
	u32 mode;				/* 0x1000 */
	u32 sysbus_mode;			/* 0x1004 */
	u32 unused_1008[(0x1100 - 0x1008) / 4];	/* 0x1008 */
	u32 ch0_control;			/* 0x1100 */
	u32 ch0_tx_control;			/* 0x1104 */
	u32 ch0_rx_control;			/* 0x1108 */
	u32 unused_110c;			/* 0x110c */
	u32 ch0_txdesc_list_haddress;		/* 0x1110 */
	u32 ch0_txdesc_list_address;		/* 0x1114 */
	u32 ch0_rxdesc_list_haddress;		/* 0x1118 */
	u32 ch0_rxdesc_list_address;		/* 0x111c */
	u32 ch0_txdesc_tail_pointer;		/* 0x1120 */
	u32 unused_1124;			/* 0x1124 */
	u32 ch0_rxdesc_tail_pointer;		/* 0x1128 */
	u32 ch0_txdesc_ring_length;		/* 0x112c */
	u32 ch0_rxdesc_ring_length;		/* 0x1130 */
};

#define EQOS_DMA_MODE_SWR			BIT(0)

#define EQOS_DMA_SYSBUS_MODE_RD_OSR_LMT_MASK	GENMASK(19, 16)
#define EQOS_DMA_SYSBUS_MODE_EAME		BIT(11)
#define EQOS_DMA_SYSBUS_MODE_BLEN16		BIT(3)
#define EQOS_DMA_SYSBUS_MODE_BLEN8		BIT(2)
#define EQOS_DMA_SYSBUS_MODE_BLEN4		BIT(1)

#define EQOS_DMA_CH0_CONTROL_DSL_MASK		GENMASK(20, 18)
#define EQOS_DMA_CH0_CONTROL_PBLX8		BIT(16)

#define EQOS_DMA_CH0_TX_CONTROL_TXPBL_MASK	GENMASK(21, 16)
#define EQOS_DMA_CH0_TX_CONTROL_OSP		BIT(4)
#define EQOS_DMA_CH0_TX_CONTROL_ST		BIT(0)

#define EQOS_DMA_CH0_RX_CONTROL_RXPBL_MASK	GENMASK(21, 16)
#define EQOS_DMA_CH0_RX_CONTROL_RBSZ_MASK	GENMASK(14, 1)
#define EQOS_DMA_CH0_RX_CONTROL_SR		BIT(0)

/* One descriptor per cache line, so cache maintenance never touches a neighbour */
struct eqos_desc {
	u32 des0;
	u32 des1;
	u32 des2;
	u32 des3;
} __aligned(ARCH_DMA_MINALIGN);

#define EQOS_DESC_HW_SIZE	16	/* bytes the DMA reads; the rest is skipped (DSL) */

#define EQOS_DESC3_OWN		BIT(31)
#define EQOS_DESC3_FD		BIT(29)
#define EQOS_DESC3_LD		BIT(28)
#define EQOS_DESC3_BUF1V	BIT(24)
#define EQOS_DESC3_RX_ES	BIT(15)		/* RX write-back: error summary */
#define EQOS_DESC3_RX_PL_MASK	GENMASK(14, 0)	/* RX write-back: packet length */

#endif /* __DWC_EQOS_REGS_H */

// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Synopsys DesignWare Ethernet QoS (EQOS) MAC, ported from
 * drivers/net/dwc_eth_qos.c and dwc_eth_qos_stm32.c, which are
 * Copyright (c) 2016, NVIDIA CORPORATION.
 * Copyright (C) 2024, Marek Vasut <marex@denx.de>
 *
 * The STM32 clock and SYSCFG setup has no equivalent here: the SoC must enable
 * the MAC clocks and select the PHY interface (phy_intf_sel) before start().
 */

#include <cpu_func.h>
#include <errno.h>
#include <malloc.h>
#include <memalign.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <asm/io.h>
#include <linux/bitfield.h>
#include <linux/build_bug.h>
#include <linux/delay.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>

#include "ax_mdio.h"
#include "ax_net.h"
#include "ax_phy.h"
#include "dwc_eqos.h"
#include "dwc_eqos_regs.h"

#define EQOS_SWR_TIMEOUT_MS	50
#define EQOS_MDIO_TIMEOUT_MS	1000
#define EQOS_TX_TIMEOUT_MS	1000
#define EQOS_DRAIN_TIMEOUT_MS	1000
#define EQOS_POLL_US		10

/* AXI data width in bytes (8 as on STM32MP15): a synthesis option, not readable from the IP */
#define EQOS_AXI_BUS_WIDTH	8
#define EQOS_DESC_SKIP \
	((sizeof(struct eqos_desc) - EQOS_DESC_HW_SIZE) / EQOS_AXI_BUS_WIDTH)

#define EQOS_DESCRIPTORS_TX	4
#define EQOS_DESCRIPTORS_RX	4
#define EQOS_MAX_PACKET_SIZE	ALIGN(1568, ARCH_DMA_MINALIGN)

struct dwc_eqos {
	struct eqos_mac_regs __iomem *mac;
	struct eqos_mtl_regs __iomem *mtl;
	struct eqos_dma_regs __iomem *dma;
	u32 clk_hz;			/* CSR clock, 0: unknown */
	int mdio_bus;
	struct ax_phy_dev phy;		/* phy.drv is NULL until connected and configured */
	struct eqos_desc *tx_descs;
	struct eqos_desc *rx_descs;
	void *tx_buf;
	void *rx_buf;
	uint tx_idx;
	uint rx_idx;
	bool started;
};

static struct dwc_eqos *to_eqos(struct net_dev *port)
{
	return port->ctrl ? port->ctrl->priv : NULL;
}

/* size is rounded up to whole cache lines; start is always line aligned */
static void eqos_flush(void *start, size_t size)
{
	flush_dcache_range((ulong)start,
			   ALIGN((ulong)start + size, ARCH_DMA_MINALIGN));
}

static void eqos_inval(void *start, size_t size)
{
	invalidate_dcache_range((ulong)start,
				ALIGN((ulong)start + size, ARCH_DMA_MINALIGN));
}

/* des3 as last written by the DMA */
static u32 eqos_desc_status(struct eqos_desc *desc)
{
	eqos_inval(desc, sizeof(*desc));
	return readl(&desc->des3);
}

static void *eqos_rx_buf(struct dwc_eqos *eqos, uint idx)
{
	return eqos->rx_buf + idx * EQOS_MAX_PACKET_SIZE;
}

/* Hand RX descriptor idx and its buffer to the DMA */
static void eqos_rx_arm(struct dwc_eqos *eqos, uint idx)
{
	struct eqos_desc *desc = &eqos->rx_descs[idx];
	void *buf = eqos_rx_buf(eqos, idx);

	/* drop dirty lines, or they could be written back over the next frame */
	eqos_inval(buf, EQOS_MAX_PACKET_SIZE);

	desc->des0 = lower_32_bits((ulong)buf);
	desc->des1 = upper_32_bits((ulong)buf);
	desc->des2 = 0;
	/* the DMA must see the address before OWN */
	mb();
	desc->des3 = EQOS_DESC3_OWN | EQOS_DESC3_BUF1V;
	eqos_flush(desc, sizeof(*desc));
}

static void eqos_rx_release(struct dwc_eqos *eqos)
{
	eqos_rx_arm(eqos, eqos->rx_idx);
	writel(lower_32_bits((ulong)&eqos->rx_descs[eqos->rx_idx]),
	       &eqos->dma->ch0_rxdesc_tail_pointer);
	eqos->rx_idx = (eqos->rx_idx + 1) % EQOS_DESCRIPTORS_RX;
}

/* MDC divider for the CSR clock; unknown clock: 250-300 MHz range, as STM32 */
static u32 eqos_mdio_cr(u32 clk_hz)
{
	u32 mhz = clk_hz / 1000000;

	if (!mhz)
		return EQOS_MAC_MDIO_ADDRESS_CR_250_300;
	if (mhz < 35)
		return EQOS_MAC_MDIO_ADDRESS_CR_20_35;
	if (mhz < 60)
		return EQOS_MAC_MDIO_ADDRESS_CR_35_60;
	if (mhz < 100)
		return EQOS_MAC_MDIO_ADDRESS_CR_60_100;
	if (mhz < 150)
		return EQOS_MAC_MDIO_ADDRESS_CR_100_150;
	if (mhz < 250)
		return EQOS_MAC_MDIO_ADDRESS_CR_150_250;
	if (mhz < 300)
		return EQOS_MAC_MDIO_ADDRESS_CR_250_300;
	if (mhz < 500)
		return EQOS_MAC_MDIO_ADDRESS_CR_300_500;
	return EQOS_MAC_MDIO_ADDRESS_CR_500_800;
}

static int eqos_mdio_wait_idle(struct dwc_eqos *eqos)
{
	u32 val;
	int ret;

	ret = readl_poll_sleep_timeout(&eqos->mac->mdio_address, val,
				       !(val & EQOS_MAC_MDIO_ADDRESS_GB),
				       EQOS_POLL_US, EQOS_MDIO_TIMEOUT_MS * 1000);
	if (ret)
		printf("EQOS: MDIO busy, MAC_MDIO_ADDRESS=0x%08x\n", val);
	return ret;
}

/* One MDIO frame; data is the value to write (ignored by a read) */
static int eqos_mdio_xfer(struct dwc_eqos *eqos, int addr, int devad, int reg,
			  u32 op, u16 data)
{
	bool c45 = devad != AX_MDIO_DEVAD_NONE;
	u32 val;
	int ret;

	ret = eqos_mdio_wait_idle(eqos);
	if (ret)
		return ret;

	val = readl(&eqos->mac->mdio_address) & EQOS_MAC_MDIO_ADDRESS_SKAP;
	val |= FIELD_PREP(EQOS_MAC_MDIO_ADDRESS_PA_MASK, addr) |
	       FIELD_PREP(EQOS_MAC_MDIO_ADDRESS_RDA_MASK, c45 ? devad : reg) |
	       FIELD_PREP(EQOS_MAC_MDIO_ADDRESS_CR_MASK, eqos_mdio_cr(eqos->clk_hz)) |
	       FIELD_PREP(EQOS_MAC_MDIO_ADDRESS_GOC_MASK, op) |
	       (c45 ? EQOS_MAC_MDIO_ADDRESS_C45E : 0) |
	       EQOS_MAC_MDIO_ADDRESS_GB;

	writel((c45 ? FIELD_PREP(EQOS_MAC_MDIO_DATA_RA_MASK, reg) : 0) | data,
	       &eqos->mac->mdio_data);
	writel(val, &eqos->mac->mdio_address);

	return eqos_mdio_wait_idle(eqos);
}

static int eqos_mdio_read(void *priv, int addr, int devad, int reg)
{
	struct dwc_eqos *eqos = priv;
	int ret;

	ret = eqos_mdio_xfer(eqos, addr, devad, reg,
			     EQOS_MAC_MDIO_ADDRESS_GOC_READ, 0);
	if (ret)
		return ret;

	return readl(&eqos->mac->mdio_data) & EQOS_MAC_MDIO_DATA_GD_MASK;
}

static int eqos_mdio_write(void *priv, int addr, int devad, int reg, u16 val)
{
	return eqos_mdio_xfer(priv, addr, devad, reg,
			      EQOS_MAC_MDIO_ADDRESS_GOC_WRITE, val);
}

static const struct ax_mdio_ops eqos_mdio_ops = {
	.read = eqos_mdio_read,
	.write = eqos_mdio_write,
};

static int dwc_eqos_write_hwaddr(struct net_dev *port)
{
	struct dwc_eqos *eqos = to_eqos(port);
	const u8 *mac = port->enetaddr;

	if (!eqos)
		return -EINVAL;

	writel(mac[5] << 8 | mac[4], &eqos->mac->address0_high);
	writel((u32)mac[3] << 24 | mac[2] << 16 | mac[1] << 8 | mac[0],
	       &eqos->mac->address0_low);

	return 0;
}

/* Connect and configure the first PHY that answers on the MAC's MDIO bus */
static int eqos_phy_init(struct net_dev *port, struct dwc_eqos *eqos)
{
	struct ax_phy_dev *phy = &eqos->phy;
	int addr, ret = -ENODEV;

	for (addr = 0; addr < 32; addr++) {
		ret = ax_phy_connect(phy, eqos->mdio_bus, addr, port->phy_interface);
		if (!ret || ret == -ETIMEDOUT)
			break;
	}
	if (ret) {
		printf("EQOS: no PHY on MDIO bus %d (%d)\n", eqos->mdio_bus, ret);
		goto err;
	}

	if (port->max_speed < SPEED_1000)
		phy->supported &= ~(SUPPORTED_1000baseT_Half |
				    SUPPORTED_1000baseT_Full);

	ret = ax_phy_config(phy);
	if (ret < 0) {
		printf("EQOS: PHY %s config failed (%d)\n", phy->drv->name, ret);
		goto err;
	}

	printf("EQOS: PHY %s (id 0x%08x) at MDIO bus %d addr 0x%x\n",
	       phy->drv->name, phy->phy_id, phy->bus, phy->addr);
	return 0;
err:
	phy->drv = NULL;
	return ret;
}

static int eqos_adjust_link(struct dwc_eqos *eqos)
{
	u32 val;

	switch (eqos->phy.speed) {
	case SPEED_1000:
		val = 0;
		break;
	case SPEED_100:
		val = EQOS_MAC_CONFIGURATION_PS | EQOS_MAC_CONFIGURATION_FES;
		break;
	case SPEED_10:
		val = EQOS_MAC_CONFIGURATION_PS;
		break;
	default:
		printf("EQOS: invalid speed %d\n", eqos->phy.speed);
		return -EINVAL;
	}
	if (eqos->phy.duplex)
		val |= EQOS_MAC_CONFIGURATION_DM;

	clrsetbits_le32(&eqos->mac->configuration,
			EQOS_MAC_CONFIGURATION_PS | EQOS_MAC_CONFIGURATION_FES |
			EQOS_MAC_CONFIGURATION_DM, val);

	/* WAR: flush the TX queue when switching to half duplex */
	if (!eqos->phy.duplex)
		setbits_le32(&eqos->mtl->txq0_operation_mode,
			     EQOS_MTL_TXQ0_OPERATION_MODE_FTQ);

	return 0;
}

/* Returns the TX queue size, encoded as (bytes / 256) - 1 */
static u32 eqos_config_mtl(struct dwc_eqos *eqos)
{
	u32 val, tqs, rqs, rfd, rfa;

	/* store and forward both ways: no jumbo frames */
	setbits_le32(&eqos->mtl->txq0_operation_mode,
		     EQOS_MTL_TXQ0_OPERATION_MODE_TSF |
		     FIELD_PREP(EQOS_MTL_TXQ0_OPERATION_MODE_TXQEN_MASK,
				EQOS_MTL_TXQ0_OPERATION_MODE_TXQEN_ENABLED));
	writel(0x10, &eqos->mtl->txq0_quantum_weight);
	setbits_le32(&eqos->mtl->rxq0_operation_mode,
		     EQOS_MTL_RXQ0_OPERATION_MODE_RSF);

	/* all FIFO RAM for queue 0; the feature fields are log2(bytes / 128) */
	val = readl(&eqos->mac->hw_feature1);
	tqs = (128 << FIELD_GET(EQOS_MAC_HW_FEATURE1_TXFIFOSIZE_MASK, val)) / 256 - 1;
	rqs = (128 << FIELD_GET(EQOS_MAC_HW_FEATURE1_RXFIFOSIZE_MASK, val)) / 256 - 1;

	clrsetbits_le32(&eqos->mtl->txq0_operation_mode,
			EQOS_MTL_TXQ0_OPERATION_MODE_TQS_MASK,
			FIELD_PREP(EQOS_MTL_TXQ0_OPERATION_MODE_TQS_MASK, tqs));
	clrsetbits_le32(&eqos->mtl->rxq0_operation_mode,
			EQOS_MTL_RXQ0_OPERATION_MODE_RQS_MASK,
			FIELD_PREP(EQOS_MTL_RXQ0_OPERATION_MODE_RQS_MASK, rqs));

	/* flow control needs a FIFO of 4 KiB or more */
	if (rqs < 4096 / 256 - 1)
		return tqs;

	if (rqs == 4096 / 256 - 1) {
		/* too small for the usual margins: overflow is still possible */
		rfd = 0x3;	/* Full-3K */
		rfa = 0x1;	/* Full-1.5K */
	} else if (rqs == 8192 / 256 - 1) {
		rfd = 0x6;	/* Full-4K */
		rfa = 0xa;	/* Full-6K */
	} else if (rqs == 16384 / 256 - 1) {
		rfd = 0x6;	/* Full-4K */
		rfa = 0x12;	/* Full-10K */
	} else {
		rfd = 0x6;	/* Full-4K */
		rfa = 0x1e;	/* Full-16K */
	}
	clrsetbits_le32(&eqos->mtl->rxq0_operation_mode,
			EQOS_MTL_RXQ0_OPERATION_MODE_RFD_MASK |
			EQOS_MTL_RXQ0_OPERATION_MODE_RFA_MASK,
			EQOS_MTL_RXQ0_OPERATION_MODE_EHFC |
			FIELD_PREP(EQOS_MTL_RXQ0_OPERATION_MODE_RFD_MASK, rfd) |
			FIELD_PREP(EQOS_MTL_RXQ0_OPERATION_MODE_RFA_MASK, rfa));

	return tqs;
}

static void eqos_config_mac(struct dwc_eqos *eqos)
{
	clrsetbits_le32(&eqos->mac->rxq_ctrl0, EQOS_MAC_RXQ_CTRL0_RXQ0EN_MASK,
			EQOS_MAC_RXQ_CTRL0_RXQ0EN_ENABLED_DCB);
	setbits_le32(&eqos->mac->rxq_ctrl1, EQOS_MAC_RXQ_CTRL1_MCBCQEN);
	setbits_le32(&eqos->mac->packet_filter, EQOS_MAC_PACKET_FILTER_PR);

	/* flow control: maximum pause time, no priorities */
	clrbits_le32(&eqos->mac->txq_prty_map0, EQOS_MAC_TXQ_PRTY_MAP0_PSTQ0_MASK);
	clrbits_le32(&eqos->mac->rxq_ctrl2, EQOS_MAC_RXQ_CTRL2_PSRQ0_MASK);
	setbits_le32(&eqos->mac->q0_tx_flow_ctrl,
		     EQOS_MAC_Q0_TX_FLOW_CTRL_PT_MASK |
		     EQOS_MAC_Q0_TX_FLOW_CTRL_TFE);
	setbits_le32(&eqos->mac->rx_flow_ctrl, EQOS_MAC_RX_FLOW_CTRL_RFE);

	clrsetbits_le32(&eqos->mac->configuration,
			EQOS_MAC_CONFIGURATION_GPSLCE |
			EQOS_MAC_CONFIGURATION_WD |
			EQOS_MAC_CONFIGURATION_JD |
			EQOS_MAC_CONFIGURATION_JE,
			EQOS_MAC_CONFIGURATION_CST |
			EQOS_MAC_CONFIGURATION_ACS);
}

static void eqos_config_dma(struct dwc_eqos *eqos, u32 tqs)
{
	ulong addr;
	uint i;

	BUILD_BUG_ON(EQOS_DESC_SKIP > FIELD_MAX(EQOS_DMA_CH0_CONTROL_DSL_MASK));

	setbits_le32(&eqos->dma->ch0_control, EQOS_DMA_CH0_CONTROL_PBLX8 |
		     FIELD_PREP(EQOS_DMA_CH0_CONTROL_DSL_MASK, EQOS_DESC_SKIP));

	/* a burst must stay below half the TX FIFO, which gives pbl = tqs + 1 */
	clrsetbits_le32(&eqos->dma->ch0_tx_control,
			EQOS_DMA_CH0_TX_CONTROL_TXPBL_MASK,
			EQOS_DMA_CH0_TX_CONTROL_OSP |
			FIELD_PREP(EQOS_DMA_CH0_TX_CONTROL_TXPBL_MASK,
				   min_t(u32, tqs + 1, 32)));
	clrsetbits_le32(&eqos->dma->ch0_rx_control,
			EQOS_DMA_CH0_RX_CONTROL_RXPBL_MASK |
			EQOS_DMA_CH0_RX_CONTROL_RBSZ_MASK,
			FIELD_PREP(EQOS_DMA_CH0_RX_CONTROL_RXPBL_MASK, 8) |
			FIELD_PREP(EQOS_DMA_CH0_RX_CONTROL_RBSZ_MASK,
				   EQOS_MAX_PACKET_SIZE));

	writel(FIELD_PREP(EQOS_DMA_SYSBUS_MODE_RD_OSR_LMT_MASK, 2) |
	       EQOS_DMA_SYSBUS_MODE_EAME | EQOS_DMA_SYSBUS_MODE_BLEN16 |
	       EQOS_DMA_SYSBUS_MODE_BLEN8 | EQOS_DMA_SYSBUS_MODE_BLEN4,
	       &eqos->dma->sysbus_mode);

	eqos->tx_idx = 0;
	eqos->rx_idx = 0;
	memset(eqos->tx_descs, 0, EQOS_DESCRIPTORS_TX * sizeof(*eqos->tx_descs));
	eqos_flush(eqos->tx_descs, EQOS_DESCRIPTORS_TX * sizeof(*eqos->tx_descs));
	for (i = 0; i < EQOS_DESCRIPTORS_RX; i++)
		eqos_rx_arm(eqos, i);

	/* TX tail at the first descriptor: the DMA owns none */
	addr = (ulong)eqos->tx_descs;
	writel(upper_32_bits(addr), &eqos->dma->ch0_txdesc_list_haddress);
	writel(lower_32_bits(addr), &eqos->dma->ch0_txdesc_list_address);
	writel(EQOS_DESCRIPTORS_TX - 1, &eqos->dma->ch0_txdesc_ring_length);
	writel(lower_32_bits(addr), &eqos->dma->ch0_txdesc_tail_pointer);

	/* RX tail at the last descriptor: the DMA owns all */
	addr = (ulong)eqos->rx_descs;
	writel(upper_32_bits(addr), &eqos->dma->ch0_rxdesc_list_haddress);
	writel(lower_32_bits(addr), &eqos->dma->ch0_rxdesc_list_address);
	writel(EQOS_DESCRIPTORS_RX - 1, &eqos->dma->ch0_rxdesc_ring_length);
	addr = (ulong)&eqos->rx_descs[EQOS_DESCRIPTORS_RX - 1];
	writel(lower_32_bits(addr), &eqos->dma->ch0_rxdesc_tail_pointer);
}

static void dwc_eqos_stop(struct net_dev *port)
{
	struct dwc_eqos *eqos = to_eqos(port);
	u32 val;

	if (!eqos || !eqos->started)
		return;
	eqos->started = false;

	clrbits_le32(&eqos->dma->ch0_tx_control, EQOS_DMA_CH0_TX_CONTROL_ST);

	/* TRCSTS 1: the MTL is reading a frame out to the MAC */
	if (readl_poll_sleep_timeout(&eqos->mtl->txq0_debug, val,
				     FIELD_GET(EQOS_MTL_TXQ0_DEBUG_TRCSTS_MASK, val) != 1 &&
				     !(val & EQOS_MTL_TXQ0_DEBUG_TXQSTS),
				     EQOS_POLL_US, EQOS_DRAIN_TIMEOUT_MS * 1000))
		printf("EQOS: TX drain timeout, MTL_TXQ0_DEBUG=0x%08x\n", val);

	clrbits_le32(&eqos->mac->configuration,
		     EQOS_MAC_CONFIGURATION_TE | EQOS_MAC_CONFIGURATION_RE);

	/* the RX DMA still runs here and empties the queue while it has descriptors */
	if (readl_poll_sleep_timeout(&eqos->mtl->rxq0_debug, val,
				     !(val & (EQOS_MTL_RXQ0_DEBUG_PRXQ_MASK |
					      EQOS_MTL_RXQ0_DEBUG_RXQSTS_MASK)),
				     EQOS_POLL_US, EQOS_DRAIN_TIMEOUT_MS * 1000))
		printf("EQOS: RX drain timeout, MTL_RXQ0_DEBUG=0x%08x\n", val);

	clrbits_le32(&eqos->dma->ch0_rx_control, EQOS_DMA_CH0_RX_CONTROL_SR);

	ax_phy_shutdown(&eqos->phy);
}

static int dwc_eqos_start(struct net_dev *port)
{
	struct dwc_eqos *eqos = to_eqos(port);
	u32 val;
	int ret;

	if (!eqos)
		return -EINVAL;

	switch (port->phy_interface) {
	case AX_PHY_INTERFACE_MODE_MII:
	case AX_PHY_INTERFACE_MODE_GMII:
	case AX_PHY_INTERFACE_MODE_RMII:
	case AX_PHY_INTERFACE_MODE_RGMII:
	case AX_PHY_INTERFACE_MODE_RGMII_ID:
	case AX_PHY_INTERFACE_MODE_RGMII_RXID:
	case AX_PHY_INTERFACE_MODE_RGMII_TXID:
		break;
	default:
		printf("EQOS: PHY interface %d not supported\n", port->phy_interface);
		return -EINVAL;
	}

	dwc_eqos_stop(port);

	setbits_le32(&eqos->dma->mode, EQOS_DMA_MODE_SWR);
	ret = readl_poll_sleep_timeout(&eqos->dma->mode, val,
				       !(val & EQOS_DMA_MODE_SWR),
				       EQOS_POLL_US, EQOS_SWR_TIMEOUT_MS * 1000);
	if (ret) {
		/* SWR only clears when every MAC clock runs, the PHY's RX clock included */
		printf("EQOS: reset stuck, DMA_MODE=0x%08x (check MAC/PHY clocks)\n", val);
		return ret;
	}

	if (eqos->clk_hz)
		writel(eqos->clk_hz / 1000000 - 1, &eqos->mac->us_tic_counter);

	if (!eqos->phy.drv || eqos->phy.interface != port->phy_interface) {
		ret = eqos_phy_init(port, eqos);
		if (ret)
			return ret;
	}

	ret = ax_phy_startup(&eqos->phy);
	if (ret < 0) {
		printf("EQOS: PHY startup failed (%d)\n", ret);
		goto err_phy;
	}
	if (!eqos->phy.link) {
		printf("EQOS: no link\n");
		ret = -EAGAIN;
		goto err_phy;
	}

	ret = eqos_adjust_link(eqos);
	if (ret)
		goto err_phy;

	val = eqos_config_mtl(eqos);
	eqos_config_mac(eqos);
	dwc_eqos_write_hwaddr(port);
	eqos_config_dma(eqos, val);

	setbits_le32(&eqos->dma->ch0_tx_control, EQOS_DMA_CH0_TX_CONTROL_ST);
	setbits_le32(&eqos->dma->ch0_rx_control, EQOS_DMA_CH0_RX_CONTROL_SR);
	setbits_le32(&eqos->mac->configuration,
		     EQOS_MAC_CONFIGURATION_TE | EQOS_MAC_CONFIGURATION_RE);
	eqos->started = true;

	printf("EQOS: link up, %d Mbit/s %s duplex\n", eqos->phy.speed,
	       eqos->phy.duplex ? "full" : "half");
	return 0;

err_phy:
	ax_phy_shutdown(&eqos->phy);
	return ret;
}

static int dwc_eqos_send(struct net_dev *port, void *packet, int length)
{
	struct dwc_eqos *eqos = to_eqos(port);
	struct eqos_desc *desc;
	u32 val;
	int ret;

	if (!eqos || !eqos->started || length <= 0 || length > EQOS_MAX_PACKET_SIZE)
		return -EINVAL;

	memcpy(eqos->tx_buf, packet, length);
	eqos_flush(eqos->tx_buf, length);

	desc = &eqos->tx_descs[eqos->tx_idx];
	eqos->tx_idx = (eqos->tx_idx + 1) % EQOS_DESCRIPTORS_TX;

	desc->des0 = lower_32_bits((ulong)eqos->tx_buf);
	desc->des1 = upper_32_bits((ulong)eqos->tx_buf);
	desc->des2 = length;
	/* the DMA must see the rest of the descriptor before OWN */
	mb();
	desc->des3 = EQOS_DESC3_OWN | EQOS_DESC3_FD | EQOS_DESC3_LD | length;
	eqos_flush(desc, sizeof(*desc));

	writel(lower_32_bits((ulong)&eqos->tx_descs[eqos->tx_idx]),
	       &eqos->dma->ch0_txdesc_tail_pointer);

	ret = read_poll_timeout(eqos_desc_status, val, !(val & EQOS_DESC3_OWN),
				1, EQOS_TX_TIMEOUT_MS * 1000, desc);
	if (ret)
		printf("EQOS: TX timeout, TDES3=0x%08x MTL_TXQ0_DEBUG=0x%08x\n",
		       val, readl(&eqos->mtl->txq0_debug));
	return ret;
}

/* Frame length, 0: nothing received, -EIO: bad frame (dropped) */
static int dwc_eqos_recv(struct net_dev *port, int flags, uchar **packetp)
{
	struct dwc_eqos *eqos = to_eqos(port);
	int length;
	u32 val;

	if (!eqos || !eqos->started)
		return -EINVAL;

	val = eqos_desc_status(&eqos->rx_descs[eqos->rx_idx]);
	if (val & EQOS_DESC3_OWN)
		return 0;

	length = FIELD_GET(EQOS_DESC3_RX_PL_MASK, val);
	/* a good frame fits in one buffer, so it has both FD and LD */
	if ((val & EQOS_DESC3_RX_ES) || !(val & EQOS_DESC3_FD) ||
	    !(val & EQOS_DESC3_LD) || length > EQOS_MAX_PACKET_SIZE) {
		printf("EQOS: RX error, RDES3=0x%08x\n", val);
		eqos_rx_release(eqos);
		return -EIO;
	}

	*packetp = eqos_rx_buf(eqos, eqos->rx_idx);
	eqos_inval(*packetp, length);

	return length;
}

/* Poll the next RX descriptor: 1 = frame pending, 0 = timeout */
static int dwc_eqos_wait_rx(struct net_dev *port, uint timeout_ms)
{
	struct dwc_eqos *eqos = to_eqos(port);
	ulong start = get_timer(0);

	if (!eqos || !eqos->started)
		return -EINVAL;

	while (eqos_desc_status(&eqos->rx_descs[eqos->rx_idx]) & EQOS_DESC3_OWN) {
		if (get_timer(start) >= timeout_ms)
			return 0;
		udelay(EQOS_POLL_US);
	}

	return 1;
}

static int dwc_eqos_free_pkt(struct net_dev *port, uchar *packet, int length)
{
	struct dwc_eqos *eqos = to_eqos(port);

	if (!eqos || !eqos->started || packet != eqos_rx_buf(eqos, eqos->rx_idx))
		return -EINVAL;

	eqos_rx_release(eqos);
	return 0;
}

/* Runs once from ax_eth_ctrl_get(), which frees priv and ports[] on failure */
static int dwc_eqos_probe(struct ax_eth_ctrl *c)
{
	struct dwc_eqos *eqos = c->priv;
	struct net_dev *port = c->ports;
	int ret = -ENOMEM;

	if (!c->base || c->desc->nports != 1)
		return -EINVAL;

	eqos->mac = c->base + EQOS_MAC_REGS_BASE;
	eqos->mtl = c->base + EQOS_MTL_REGS_BASE;
	eqos->dma = c->base + EQOS_DMA_REGS_BASE;
	eqos->clk_hz = c->desc->ref_clk_hz;

	eqos->tx_descs = memalign(ARCH_DMA_MINALIGN,
				  EQOS_DESCRIPTORS_TX * sizeof(*eqos->tx_descs));
	eqos->rx_descs = memalign(ARCH_DMA_MINALIGN,
				  EQOS_DESCRIPTORS_RX * sizeof(*eqos->rx_descs));
	eqos->tx_buf = memalign(ARCH_DMA_MINALIGN, EQOS_MAX_PACKET_SIZE);
	eqos->rx_buf = memalign(ARCH_DMA_MINALIGN,
				EQOS_DESCRIPTORS_RX * EQOS_MAX_PACKET_SIZE);
	if (!eqos->tx_descs || !eqos->rx_descs || !eqos->tx_buf || !eqos->rx_buf)
		goto err;

	/* highest free bus: the HCP driver uses fixed numbers from 0 up */
	for (eqos->mdio_bus = AX_MDIO_MAX - 1; eqos->mdio_bus >= 0; eqos->mdio_bus--) {
		ret = ax_mdio_register(eqos->mdio_bus, &eqos_mdio_ops, eqos, 0);
		if (ret != -EBUSY)
			break;
	}
	if (ret) {
		printf("EQOS: no free MDIO bus (%d)\n", ret);
		goto err;
	}

	port->max_speed = SPEED_1000;
	port->phy_interface = AX_PHY_INTERFACE_MODE_RGMII;
	ax_net_random_ethaddr(port->enetaddr);

	printf("EQOS: base=%p version=0x%08x MDIO bus %d\n", c->base,
	       readl(&eqos->mac->version), eqos->mdio_bus);
	return 0;

err:
	free(eqos->tx_descs);
	free(eqos->rx_descs);
	free(eqos->tx_buf);
	free(eqos->rx_buf);
	return ret;
}

static const struct ax_eth_ops dwc_eqos_ops = {
	.probe = dwc_eqos_probe,
	.start = dwc_eqos_start,
	.stop = dwc_eqos_stop,
	.send = dwc_eqos_send,
	.recv = dwc_eqos_recv,
	.wait_rx = dwc_eqos_wait_rx,
	.free_pkt = dwc_eqos_free_pkt,
	.write_hwaddr = dwc_eqos_write_hwaddr,
};

const struct ax_eth_driver dwc_eqos_driver = {
	.name = "dwc_eqos",
	.ops = &dwc_eqos_ops,
	.priv_size = sizeof(struct dwc_eqos),
};

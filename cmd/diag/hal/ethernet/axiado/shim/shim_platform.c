/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>
#include <asm/io.h>
#include <asm/unaligned.h>
#include <linux/delay.h>
#include <linux/iopoll.h>
#include <linux/bitmap.h>
#include <irq_func.h>

#include "ax_mdio.h"
#include "axiado_hcp.h"
#include "shim_platform.h"
#include "mac_config.h"
#include "phy_interrupt.h"
#include "shim_common.h"

struct axiado_hcp *hcp;

/*
 * HCP shim MDIO: the PHY address is the MAC index (0-4); the phy_mask given at
 * registration already filtered the address, MAX_MAC_CNT only protects the shim.
 */
static int shim_mdio_read(void *priv, int phy_addr, int devad, int regnum)
{
	u32 val = 0;
	int ret;

	if (phy_addr >= MAX_MAC_CNT)
		return -ENODEV;

	if (devad == AX_MDIO_DEVAD_NONE)
		ret = mdiobus_reg_read(phy_addr, regnum, &val);
	else
		ret = mdiobus_reg_read_c45(phy_addr, devad, regnum, &val);

	return ret ? ret : (int)val;
}

static int shim_mdio_write(void *priv, int phy_addr, int devad,
			   int regnum, u16 value)
{
	if (phy_addr >= MAX_MAC_CNT)
		return -ENODEV;

	if (devad == AX_MDIO_DEVAD_NONE)
		mdiobus_reg_write(phy_addr, regnum, value);
	else
		mdiobus_reg_write_c45(phy_addr, devad, regnum, value);

	return 0;
}

static const struct ax_mdio_ops shim_mdio_ops = {
	.read = shim_mdio_read,
	.write = shim_mdio_write,
};

/*
 * RMII MDIO bus of one MAC (priv = MAC index): phy_addr is the real address
 * on the wire, it goes in the command next to the register. Clause 22 only.
 */
static int shim_rmii_mdio_read(void *priv, int phy_addr, int devad, int regnum)
{
	u32 val = 0;
	int ret;

	if (devad != AX_MDIO_DEVAD_NONE)
		return -ENOSYS;

	ret = mdiobus_reg_read((long)priv, (phy_addr << 5) | regnum, &val);
	return ret ? ret : (int)val;
}

static int shim_rmii_mdio_write(void *priv, int phy_addr, int devad,
				int regnum, u16 value)
{
	if (devad != AX_MDIO_DEVAD_NONE)
		return -ENOSYS;

	mdiobus_reg_write((long)priv, (phy_addr << 5) | regnum, value);
	return 0;
}

static const struct ax_mdio_ops shim_rmii_mdio_ops = {
	.read = shim_rmii_mdio_read,
	.write = shim_rmii_mdio_write,
};

/**
 * shim_register_mac_interrupts - Register interrupt handlers for enabled MACs
 * @phy_mask: Bitmask of MACs that have a phy-handle in Device Tree
 *
 * Registers custom interrupt handlers for MACs that have IRQs configured
 * and an external PHY (phy-handle in DT). MACs without phy-handle (e.g.
 * DC-SCI interfaces) have no PHY to generate link-change interrupts, so
 * registering a handler would only cause spurious IRQ storms.
 *
 * Return: 0 on success, negative on error (non-fatal for individual MACs)
 */
int shim_register_mac_interrupts(u8 mac)
{
    u32 irq;

    irq = XGMII_IRQ_NUM + mac;
    hcp->mac_cfg[mac].id = mac; 
    hcp->mac_cfg[mac].irq = irq; 

#if (CONFIG_AXIADO_HCP_DATAPATH_EIP & CONFIG_AXIADO_HCP_EIP_IRQ)
    irq_install_handler(IRQ_VEC(irq, IRQ_TRIGGER_LEVEL), shim_phy_interrupt_handler, &hcp->mac_cfg[mac]);
    shim_irq_enable(mac);
#elif CONFIG_AXIADO_HCP_DATAPATH_HCP
    irq_install_handler(IRQ_VEC(irq, IRQ_TRIGGER_LEVEL), hfifo_phy_interrupt_handler, &hcp->mac_cfg[mac]);
    hfifo_irq_enable(mac);
#endif

    printf("Registered IRQ %d for MAC-%u\n", hcp->mac_cfg[mac].irq, mac);

    return 0;
}
int shim_subsystem_init(struct axiado_hcp *dev)
{
    int ret, mac;

    if (!dev)
        return -EINVAL;

    hcp = dev;

    /* PHY address = MAC index; bus 0 */
    ret = ax_mdio_register(AX_HCP_MDIO_BUS, &shim_mdio_ops, hcp, GENMASK(MAX_MAC_CNT - 1, 0));
    if (ret)
        printf("HCP MDIO register failed (%d)\n", ret);

    for (mac = AX_HCP_RMII_MAC_MIN; !ret && mac <= AX_HCP_RMII_MAC_MAX; mac++) {
        ret = ax_mdio_register(AX_HCP_RMII_MDIO_BUS(mac), &shim_rmii_mdio_ops,
                (void *)(long)mac, BIT(AX_HCP_RMII_PHY_ADDR));
        if (ret)
            printf("HCP RMII%d MDIO register failed (%d)\n", mac - 1, ret);
    }

    return ret;
}

void __iomem *shim_get_virt_base_addr(void)
{
    return hcp->shim;
}

u32 shim_read_word(const u32 offset)
{
    return readl(hcp->shim + offset);
}

void shim_write_word(const u32 offset, const u32 value_in)
{
    writel(value_in, hcp->shim + offset);
}

u32 eip_read_word(const u32 offset)
{
    return readl(hcp->eip + offset);
}

void eip_write_word(const u32 offset, const u32 value_in)
{
    writel(value_in, hcp->eip + offset);
}

u32 shim_read_phy_word(const u32 offset)
{
    return readl(hcp->phys + offset);
}

void shim_write_phy_word(const u32 offset, const u32 value_in)
{
    writel(value_in, hcp->phys + offset);
}

u32 rxaui_read_phy_word(const u32 offset)
{
    return shim_read_phy_word(RXAUI_BASE + offset);
}

void rxaui_write_phy_word(const u32 offset, const u32 value_in)
{
    shim_write_phy_word(RXAUI_BASE + offset, value_in);
}

/* SGMII PCS auto-negotiation of a 1G MAC (1-4): off for an external Marvell PHY in loopback */
void shim_sgmii_set_an(u8 mac_idx, bool on)
{
    u32 reg = SGMII_BASE + (mac_idx - 1) * SGMII_CONFIG_RANGE + 0x1c00;

    if (mac_idx < 1 || mac_idx >= MAX_MAC_CNT)
        return;

    if (on)
        shim_write_phy_word(reg, shim_read_phy_word(reg) | BIT(12));
    else
        shim_write_phy_word(reg, shim_read_phy_word(reg) & ~BIT(12));
}

/**
 * hfifo_packet_tx - Xmit the buffer using Host FIFO
 * @buff: data buffer to transmit
 * @len: length of buffer
 * Return: 0 on success and < 0 on failure
 */
int hfifo_packet_tx(u8 *buf, u32 len)
{
    void __iomem *base = shim_get_virt_base_addr();
    void __iomem *fifo0 = base + TX_PACKET_FIFO_0;
    void __iomem *fifo1 = base + TX_PACKET_FIFO_1;
    void __iomem *wdata = base + TX_PACKET_FIFO_WDATA;
    u32 nwords = DIV_ROUND_UP(len, 4);
    u32 val, i;
    int ret;

    /*
     * Reset TX FIFO before each packet (HW workaround for stale EOP).
     * RST is a trigger bit, so write it alone: no read-modify-write.
     */
    writel(BIT(TX_FIFO_RST), fifo0);

    /* Wait for FIFO ready after reset */
    ret = readl_poll_timeout(fifo0, val, val & BIT(TX_FIFO_RDY), 100);
    if (ret) {
        pr_err("Timedout for TX_FIFO_RDY\n");
        return ret;
    }

    /* Mark start of packet (SOP/EOP/MOD are the only fields in FIFO_1) */
    writel(BIT(TX_FIFO_SOP), fifo1);

    /*
     * Burst-write packet data to FIFO. Stores to one Device address stay
     * in order, so skip the dmb that writel() puts before each word.
     */
    for (i = 0; i < nwords; i++, buf += 4)
        writel_relaxed(get_unaligned((u32 *)buf), wdata);

    /* writel() below has the dmb that orders the data before EOP */
    /* Mark end of packet with mod field (valid bytes in last word) */
    writel(BIT(TX_FIFO_EOP) | ((len & 0x3) << TX_FIFO_MOD), fifo1);

    return 0;
}

/**
 * hfifo_reset_rx - Reset the Rx FIFO Regs and MAC-port
 * @mac_idx:  mac index
 */
void hfifo_reset_rx(u8 mac_idx)
{
    void __iomem *fifo0 = shim_get_virt_base_addr() + RX_PACKET_FIFO_0;
    u32 val;
    u8 port;

    if (!mac_idx)
        port = 4;
    else
        port = mac_idx - 1;

    val = readl(fifo0);
    /* Clear stale port-select bits (6:4) before programming the new port */
    val &= ~GENMASK(6, 4);
    /* W1C: clear OVF/DAV monitor; W1TRG: trigger FIFO reset */
    val |= BIT(RX_FIFO_OVF_MON) | BIT(RX_FIFO_DAV_MON) | BIT(RX_FIFO_RST);
    val |= port << RX_FIFO_SEL;
    writel(val, fifo0);
}

/**
 * hfifo_rx_pkt_len - Check and get the available packet length
 * @mac_idx:  mac index
 * @Return: 0 on no packet, < 0 on buff overflow, > 0 - curr packet len
 */
int hfifo_rx_pkt_len(u8 mac_idx)
{
    void __iomem *base = shim_get_virt_base_addr();
    u32 val, len, mod;
    int ret = -1;

    val = readl(base + RX_PACKET_FIFO_0);
    if (likely(val & BIT(RX_FIFO_DAV))) {
        val = readl(base + RX_PACKET_FIFO_1);
        if (val) {
            len = (val >> RX_FIFO_FRMLEN) & GENMASK(15, 0);
            mod = (val >> RX_FIFO_MOD) & GENMASK(1, 0);
            ret = len * 4 - ((4 - mod) % 4);
        }
    } else {
        if (val & (BIT(RX_FIFO_OVF) | BIT(RX_FIFO_OVF_MON) |
                    BIT(RX_FIFO_FULL)))
            ret = -1;
        else
            ret = 0;
    }

    return ret;
}

/**
 * hfifo_packet_rx - Dequeue a single packet from FIFO
 * @buf: buffer to store the dequeued data
 * @buf_len:  lenght of data buffer
 * @mac_idx:  mac index
 * @Return: buffere length dequeued
 */
int hfifo_packet_rx(u8 *buf, u32 buf_len, u8 mac_idx)
{
    void __iomem *base = shim_get_virt_base_addr();
    void __iomem *rdata = base + RX_PACKET_FIFO_RDATA;
    u32 nwords = DIV_ROUND_UP(buf_len, 4);
    u32 i;

    for (i = 0; i < nwords; i++, buf += 4)
        put_unaligned(readl(rdata), (u32 *)buf);

    /* dummy read RX_FIFO_FRMSTAT for MAC RX Frame Status */
    readl(base + RX_PACKET_FIFO_2);
    /* advance FIFO to next start-of-packet */
    writel(BIT(RX_FIFO_EOP), base + RX_PACKET_FIFO_1);

    return buf_len;
}

/**
 * shim_read_shim_stats - function to read the shim stats
 * @shim_stat: (out) array to store the stat data
 * @mac_idx:  mac index
 */
void shim_read_shim_stats(u32 shim_stat[], int mac_idx)
{
    shim_stat[0] = shim_read_word(SHIM_RX_PKTS + (mac_idx * 4));
    shim_stat[1] = shim_read_word(SHIM_RX_GOOD_PKTS + (mac_idx * 4));
    shim_stat[2] = shim_read_word(SHIM_RX_BAD_PKTS + (mac_idx * 4));
}

/**
 * shim_read_mac_rx_stats - to read the rx mac stats
 * @shim_mac_rx_stat: (out) array to store the rx mac stats data
 * @mac_idx: mac index
 */
void shim_read_mac_rx_stats(u32 shim_mac_rx_stat[], int mac_idx)
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);

    shim_mac_rx_stat[0] = shim_read_word(mac_base + SHIM_MAC_RX_GOOD);
    shim_mac_rx_stat[1] = shim_read_word(mac_base + SHIM_MAC_RX_DROP);
    shim_mac_rx_stat[2] = shim_read_word(mac_base + SHIM_MAC_RX_UNDER_SZ_ERR);
    shim_mac_rx_stat[3] = shim_read_word(mac_base + SHIM_MAC_RX_TOTAL);
    shim_mac_rx_stat[4] = shim_read_word(mac_base + SHIM_MAC_RX_CRC_ERR);
    shim_mac_rx_stat[5] = shim_read_word(mac_base + SHIM_MAC_RX_IF_IN_ERR);
    shim_mac_rx_stat[6] = shim_read_word(mac_base + SHIM_MAC_RX_OVR_SZ_ERR);
    shim_mac_rx_stat[7] = shim_read_word(mac_base + SHIM_MAC_RX_JABBER_ERR);
    shim_mac_rx_stat[8] = shim_read_word(mac_base + SHIM_MAC_RX_FRAG_ERR);
}

/**
 * shim_read_mac_tx_stats - to read the tx mac stats
 * @shim_mac_tx_stat: (out) array to store the tx mac stats data
 * @mac_idx: mac index
 */
void shim_read_mac_tx_stats(u32 shim_mac_tx_stat[], int mac_idx)
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);

    shim_mac_tx_stat[0] = shim_read_word(mac_base + SHIM_MAC_TX_TOTAL);
    shim_mac_tx_stat[1] = shim_read_word(mac_base + SHIM_MAC_TX_GOOD);
    shim_mac_tx_stat[2] = shim_read_word(mac_base + SHIM_MAC_TX_DROP);
    shim_mac_tx_stat[3] = shim_read_word(mac_base + SHIM_MAC_TX_CRC_ERR);
    shim_mac_tx_stat[4] = shim_read_word(mac_base + SHIM_MAC_TX_IF_OUT_ERR);
}

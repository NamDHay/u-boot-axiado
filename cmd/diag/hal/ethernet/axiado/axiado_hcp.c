// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>
#include <asm/io.h>
#include <linux/printk.h>
#include <time.h>
#include <linux/delay.h>
#include <linux/iopoll.h>
#include <linux/bitmap.h>
#include <malloc.h>
#include <irq_func.h>

#include "ax_diag.h"
#include "ax_pinmux.h"
#include "ax_net.h"
#include "axiado_hcp.h"
#include "shim_platform.h"
#include "phy_interrupt.h"
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
#include "eip_api.h"
#endif

/*
 * Controller probe: runs once from ax_eth_ctrl_get(). base, priv and ports[]
 * are already set up; a failure here frees priv/ports. Port number == MAC
 * index: 0 = XGMII (10G), 1..4 = SGMII (1G).
 */
static int axiado_hcp_probe(struct ax_eth_ctrl *c)
{
    struct axiado_hcp *hcp = c->priv;
    uint i;
    int ret;

    if (!hcp || !c->base || !c->phy || c->desc->nports != MAX_MAC_CNT)
        return -EINVAL;

    hcp->shim = c->base;
    hcp->phys = c->phy;
    hcp->eip  = (void __iomem *)(AX3000_CSR_BASE_ADRS_EIP);

    /* Set as default value */
    for (i = 0; i < c->desc->nports; i++) {
        c->ports[i].port = i;
        c->ports[i].max_speed = i ? AX_PHY_INTERFACE_MODE_SGMII : 
                                    AX_PHY_INTERFACE_MODE_XGMII;
        c->ports[i].phy_interface = i ? AX_PHY_INTERFACE_MODE_SGMII :
                                    AX_PHY_INTERFACE_MODE_XGMII;
        ax_net_random_ethaddr(c->ports[i].enetaddr);
        memcpy(hcp->mac_cfg[i].enetaddr, c->ports[i].enetaddr, ARP_HLEN);
    }

	printf("  CSR  base=%p\n  PHY  base=%p\n  EIP  base=%p\n", c->base, c->phy, hcp->eip);
	for (i = 0; i < c->desc->nports; i++)
		printf("  port %u: max_speed=%d phy_interface=%d enetaddr=%02x:%02x:%02x:%02x:%02x:%02x\n", i,
		       c->ports[i].max_speed, c->ports[i].phy_interface,
               c->ports[i].enetaddr[0],
               c->ports[i].enetaddr[1],
               c->ports[i].enetaddr[2],
               c->ports[i].enetaddr[3],
               c->ports[i].enetaddr[4],
               c->ports[i].enetaddr[5]);

    shim_subsystem_init(hcp);

#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
    /* frames go through the EIP-197 rings (polled), not the SHIM host FIFO */
    ret = eip_init();
    if (ret) {
        printf("EIP-197 init failed (%d)\n", ret);
        return ret;
    }
#endif

    return 0;
}

/*
 * Connect and configure the PHY of a port. RMII: the DP83822 on the port's own
 * MDIO bus at AX_HCP_RMII_PHY_ADDR; others: MDIO bus AX_HCP_MDIO_BUS, address = port.
 */
static int axiado_hcp_phy_init(struct net_dev *port, ax_phy_interface_t iface)
{
    struct axiado_hcp *hcp = port->ctrl->priv;
    struct ax_phy_dev *phy = &hcp->mac_cfg[port->port].phy;
    int bus = AX_HCP_MDIO_BUS, addr = port->port;
    int ret;

    if (iface == AX_PHY_INTERFACE_MODE_RMII) {
        bus = AX_HCP_RMII_MDIO_BUS(port->port);
        addr = AX_HCP_RMII_PHY_ADDR;
    }

    ret = ax_phy_connect(phy, bus, addr, iface);
    if (ret) {
        printf("HCP port %u: no PHY at MDIO addr 0x%x (%d)\n", port->port,
               addr, ret);
        return ret;
    }

    ret = ax_phy_config(phy);
    if (ret < 0) {
        printf("HCP port %u: PHY %s config failed (%d)\n", port->port,
               phy->drv->name, ret);
        return ret;
    }

    printf("HCP port %u: PHY %s (id 0x%08x) initialized\n", port->port,
           phy->drv->name, phy->phy_id);

    return 0;
}

/* Start a port: PHY first (all but INTERNAL), then the MAC */
static int axiado_hcp_start(struct net_dev *port)
{
    int ret;
    char name[8];

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    switch (port->phy_interface) {
        case AX_PHY_INTERFACE_MODE_RMII:
        case AX_PHY_INTERFACE_MODE_NCSI:
            if (port->port < AX_HCP_RMII_MAC_MIN ||
                port->port > AX_HCP_RMII_MAC_MAX) {
                printf("HCP port %u: RMII/NC-SI only on ports %d-%d\n", port->port,
                       AX_HCP_RMII_MAC_MIN, AX_HCP_RMII_MAC_MAX);
                return -EINVAL;
            }

            snprintf(name, sizeof(name), "RMII%u", port->port - 1);
            ax_pinmux_set_state(name);
            /* NC-SI is MAC to MAC over the RMII pins: no PHY to bring up */
            if (port->phy_interface == AX_PHY_INTERFACE_MODE_RMII) {
                ret = axiado_hcp_phy_init(port, port->phy_interface);
                if (ret)
                    return ret;
            }
            break;
        case AX_PHY_INTERFACE_MODE_SGMII:
            ret = axiado_hcp_phy_init(port, port->phy_interface);
            if (ret)
                return ret;
            break;
        case AX_PHY_INTERFACE_MODE_XGMII:
            /* 10G MAC port is RXAUI on the PHY side (see shim RXAUI_BASE) */
            ret = axiado_hcp_phy_init(port, AX_PHY_INTERFACE_MODE_RXAUI);
            if (ret)
                return ret;
            break;
        case AX_PHY_INTERFACE_MODE_INTERNAL:
            break;
        default:
            printf("Not suppport\n");
            return -EINVAL;
    };

    ret = shim_mac_init(port->port, port->phy_interface);
    if (ret) {
        printf("HCP port %u: MAC init failed (%d)\n", port->port, ret);
        return ret;
    }
    printf("SHIM and MACs initialized successfully\n");

#ifdef CONFIG_AXIADO_HCP_DATAPATH_HFIFO
    hfifo_reset_rx(port->port);
#endif

    ret = shim_register_mac_interrupts(port->port);
    if (ret) {
        printf("HCP port %u: register interrupt handler failed (%d)\n", port->port, ret);
        return ret;
    }

    return 0;
}

static void axiado_hcp_stop(struct net_dev *port)
{
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
    /* nothing to undo: the EIP rings are shared by all ports and stay up */
#else
    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return;

    hfifo_reset_rx(port->port);
#endif
}

static int axiado_hcp_send(struct net_dev *port, void *packet, int length)
{
    int ret;

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    if (length > PKTSIZE)
        length = PKTSIZE;

#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
    ret = eip_send(port->port, packet, length);
#else
    ret = hfifo_packet_tx((u8 *)packet, length);
#endif
    if (ret)
        pr_err("Error when sending frame (%d)\n", ret);

    return 0;
}

static uchar etherrxbuff[AX_PKTSIZE_ALIGN] __aligned(8); /* Receive buffer */
static int axiado_hcp_recv(struct net_dev *port, int flags, uchar **packetp)
{
    int length;

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
    /* the frame is copied out, so its RDR slot is already back with the engine */
    length = eip_recv(etherrxbuff, sizeof(etherrxbuff));
    if (length <= 0)
        return length < 0 ? -EIO : 0;
#else
    length = hfifo_rx_pkt_len(port->port);

    if (length <= 0) {
        if (length < 0) {
            hfifo_reset_rx(port->port);
            return -EIO;
        }

        return 0;
    }

    if (length > PKTSIZE_ALIGN)
        length = PKTSIZE_ALIGN;

    hfifo_packet_rx(etherrxbuff, length, port->port);
#endif

    *packetp = etherrxbuff;

    return length;
}

#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
/* Poll the RDR until a frame is pending or the timeout passes: 1 pending, 0 timeout */
static int axiado_hcp_wait_rx(struct net_dev *port, uint timeout_ms)
{
    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    return eip_wait_rx(timeout_ms);
}
#else
/* Sleep until the HFIFO RX interrupt sets the flag; 0 on timeout (the caller polls anyway) */
#define AXIADO_HCP_RX_WAIT_STEP_US	100
static int axiado_hcp_wait_rx(struct net_dev *port, uint timeout_ms)
{
    ulong start = get_timer(0);

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    /* the handler leaves the IRQ off; the caller has drained the FIFO, so re-arm it */
    hfifo_irq_enable(port->port);

    /* a frame that arrived before the re-arm will not raise the IRQ again */
    if (hfifo_rx_pkt_len(port->port))
        return 1;

    while (!hfifo_rx_ready_take(port->port)) {
        if (get_timer(start) >= timeout_ms)
            return 0;
        udelay(AXIADO_HCP_RX_WAIT_STEP_US);
    }

    return 1;
}
#endif

static int axiado_hcp_free_pkt(struct net_dev *port, uchar *packet, int length)
{
    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    return 0;
}

static int axiado_hcp_write_hwaddr(struct net_dev *port)
{
    int ret;

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    ret = shim_mac_set_hwaddr(port->port, port->enetaddr);
    if (ret)
        return ret;

    return 0;
}

static int axiado_hcp_read_rom_hwaddr(struct net_dev *port)
{
    int ret;

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    ret = shim_mac_get_hwaddr(port->port, port->enetaddr);
    if (ret)
        return ret;

    printf("MAC Address: %02x:%02x:%02x:%02x:%02x:%02x\n",
            port->enetaddr[0],
            port->enetaddr[1],
            port->enetaddr[2],
            port->enetaddr[3],
            port->enetaddr[4],
            port->enetaddr[5]);

    return 0;
}

static int axiado_hcp_set_promisc(struct net_dev *port, bool enable) 
{
    int ret;

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return -EINVAL;

    ret = shim_mac_set_promisc(port->port, enable);
    if (ret)
        return ret;

    return 0;
}

/*
 * ethtool-style statistics: get_sset_count() says how many counters there
 * are, get_strings() fills that many ETH_GSTRING_LEN names, get_stats() fills
 * that many u64 values, same order. The caller does count -> strings -> stats.
 */
static const char axiado_hcp_stat_names[][ETH_GSTRING_LEN] = {
    /* shim_read_shim_stats() */
    "shim_rx_pkts", "shim_rx_good_pkts", "shim_rx_bad_pkts",
    /* shim_read_mac_rx_stats() */
    "mac_rx_good", "mac_rx_drop", "mac_rx_undersize", "mac_rx_total",
    "mac_rx_crc_err", "mac_rx_if_in_err", "mac_rx_oversize",
    "mac_rx_jabber", "mac_rx_frag",
    /* shim_read_mac_tx_stats() */
    "mac_tx_total", "mac_tx_good", "mac_tx_drop", "mac_tx_crc_err",
    "mac_tx_if_out_err",
};

static int axiado_hcp_get_sset_count(struct net_dev *port)
{
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
    return ARRAY_SIZE(axiado_hcp_stat_names) + EIP_STAT_COUNT;
#else
    return ARRAY_SIZE(axiado_hcp_stat_names);
#endif
}

static void axiado_hcp_get_strings(struct net_dev *port, u8 *data)
{
    memcpy(data, axiado_hcp_stat_names, sizeof(axiado_hcp_stat_names));
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
    memcpy(data + sizeof(axiado_hcp_stat_names), eip_stat_names,
           sizeof(eip_stat_names));
#endif
}

static void axiado_hcp_get_stats(struct net_dev *port, u64 *data)
{
    u32 shim[3], rx[9], tx[5];
    int i, n = 0;

    if (!port->ctrl || port->port >= MAX_MAC_CNT)
        return;

    shim_read_shim_stats(shim, port->port);
    shim_read_mac_rx_stats(rx, port->port);
    shim_read_mac_tx_stats(tx, port->port);

    for (i = 0; i < ARRAY_SIZE(shim); i++)
        data[n++] = shim[i];
    for (i = 0; i < ARRAY_SIZE(rx); i++)
        data[n++] = rx[i];
    for (i = 0; i < ARRAY_SIZE(tx); i++)
        data[n++] = tx[i];

#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
    eip_get_stats(&data[n]);
#endif
}

static const struct ax_eth_ops axiado_hcp_ops = {
    .probe = axiado_hcp_probe,
    .start = axiado_hcp_start,
    .stop = axiado_hcp_stop,

    .send = axiado_hcp_send,
    .recv = axiado_hcp_recv,
    .wait_rx = axiado_hcp_wait_rx,
    .free_pkt = axiado_hcp_free_pkt,

    .set_promisc = axiado_hcp_set_promisc,

    .write_hwaddr = axiado_hcp_write_hwaddr,
    .read_rom_hwaddr = axiado_hcp_read_rom_hwaddr,

    .get_sset_count = axiado_hcp_get_sset_count,
    .get_strings = axiado_hcp_get_strings,
    .get_stats = axiado_hcp_get_stats,
};

const struct ax_eth_driver axiado_hcp_driver = {
    .name = "axiado-hcp",
    .ops = &axiado_hcp_ops,
    .priv_size = sizeof(struct axiado_hcp),
};

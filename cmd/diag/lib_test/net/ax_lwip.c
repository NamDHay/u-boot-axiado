// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * lwIP (NO_SYS) over the ax_eth_* port API, see ax_lwip.h.
 */
#include <stdio.h>
#include <time.h>

#include <linux/errno.h>
#include <linux/string.h>

#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/timeouts.h"
#include "lwip/etharp.h"
#include "lwip/ip4_addr.h"
#include "netif/ethernet.h"

#include "ax_lwip.h"

#define AX_LWIP_PORTS		5	/* HCP: MAX_MAC_CNT */
#define AX_LWIP_RX_BURST	32	/* frames per poll: do not starve the timers */
#define AX_LWIP_TXBUF		1536

struct ax_lwip {
	struct net_dev *dev;
	struct netif netif;
	bool up;
};

static struct ax_lwip ax_lwip_ports[AX_LWIP_PORTS];
static bool ax_lwip_inited;
static u8 ax_lwip_txbuf[AX_LWIP_TXBUF];
static bool ax_lwip_dbg;

void ax_lwip_debug(bool on)
{
	ax_lwip_dbg = on;
}

static void ax_lwip_dump(const char *dir, const u8 *b, int len)
{
	u16 type = b[12] << 8 | b[13];

	printf("%s len=%d type=0x%04x", dir, len, type);
	if (type == 0x0800 && len >= 38) {
		printf(" %d.%d.%d.%d > %d.%d.%d.%d proto=%d", b[26], b[27], b[28], b[29],
		       b[30], b[31], b[32], b[33], b[23]);
		if (b[23] == 6)
			printf(" tcp %d > %d flags=0x%02x", b[34] << 8 | b[35],
			       b[36] << 8 | b[37], b[47]);
	}
	printf("\n");
}

/* lwIP timeouts clock, ms */
u32_t sys_now(void)
{
	return get_timer(0);
}

static err_t ax_lwip_output(struct netif *nif, struct pbuf *p)
{
	struct ax_lwip *n = nif->state;

	if (p->tot_len > sizeof(ax_lwip_txbuf))
		return ERR_BUF;

	pbuf_copy_partial(p, ax_lwip_txbuf, p->tot_len, 0);
	if (ax_lwip_dbg && p->tot_len >= 38)
		ax_lwip_dump("TX", ax_lwip_txbuf, p->tot_len);
	return ax_lwip_dev_send(n->dev, ax_lwip_txbuf, p->tot_len) < 0 ? ERR_IF : ERR_OK;
}

static err_t ax_lwip_netif_init(struct netif *nif)
{
	struct ax_lwip *n = nif->state;

	nif->name[0] = 'a';
	nif->name[1] = 'x';
	nif->output = etharp_output;
	nif->linkoutput = ax_lwip_output;
	nif->mtu = 1500;
	nif->hwaddr_len = ETH_HWADDR_LEN;
	ax_lwip_dev_hwaddr(n->dev, nif->hwaddr);
	nif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP |
		     NETIF_FLAG_LINK_UP;
	return ERR_OK;
}

static struct ax_lwip *ax_lwip_get(struct net_dev *dev)
{
	if (!dev || ax_lwip_dev_port(dev) >= AX_LWIP_PORTS)
		return NULL;
	return &ax_lwip_ports[ax_lwip_dev_port(dev)];
}

int ax_lwip_up(struct net_dev *dev, const char *ip, const char *gw_str)
{
	struct ax_lwip *n = ax_lwip_get(dev);
	ip4_addr_t addr, mask, gw;

	if (!n)
		return -EINVAL;
	if (!ip4addr_aton(ip, &addr) || ip4_addr_isany_val(addr)) {
		printf("bad IP address '%s'\n", ip);
		return -EINVAL;
	}
	IP4_ADDR(&mask, 255, 255, 255, 0);
	ip4_addr_set_zero(&gw);
	if (gw_str && (!ip4addr_aton(gw_str, &gw) || ip4_addr_isany_val(gw))) {
		printf("bad gateway address '%s'\n", gw_str);
		return -EINVAL;
	}

	if (!ax_lwip_inited) {
		lwip_init();
		ax_lwip_inited = true;
	}
	if (n->up)
		netif_remove(&n->netif);

	n->dev = dev;
	if (!netif_add(&n->netif, &addr, &mask, &gw, n, ax_lwip_netif_init,
		       ethernet_input))
		return -ENOMEM;
	netif_set_default(&n->netif);
	netif_set_up(&n->netif);
	n->up = true;

	printf("port %u: IP %s netmask 255.255.255.0 gateway %s\n",
	       ax_lwip_dev_port(dev), ip, gw_str ? gw_str : "none");
	return 0;
}

struct netif *ax_lwip_netif(struct net_dev *dev)
{
	struct ax_lwip *n = ax_lwip_get(dev);

	return n && n->up ? &n->netif : NULL;
}

void ax_lwip_poll(struct net_dev *dev, uint wait_ms)
{
	struct ax_lwip *n = ax_lwip_get(dev);
	struct pbuf *p;
	u8 *pkt;
	int len, i;

	if (!n || !n->up)
		return;

	for (i = 0; i < AX_LWIP_RX_BURST; i++) {
		len = ax_lwip_dev_recv(dev, &pkt);
		if (len <= 0)
			break;
		if (ax_lwip_dbg && len >= 38)
			ax_lwip_dump("RX", pkt, len);
		p = pbuf_alloc(PBUF_RAW, len, PBUF_POOL);
		if (p) {
			pbuf_take(p, pkt, len);
			if (n->netif.input(p, &n->netif) != ERR_OK)
				pbuf_free(p);
		}
		ax_lwip_dev_free(dev, pkt, len);
	}

	sys_check_timeouts();

	/* an RX interrupt ends the sleep early; a lost one costs wait_ms */
	if (wait_ms && !i)
		ax_lwip_dev_wait(dev, wait_ms);
}

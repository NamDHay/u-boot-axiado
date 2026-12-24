// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * struct net_dev access for the lwIP port (see ax_lwip.h for why this is
 * a file of its own).
 */
#include <stdio.h>
#include <vsprintf.h>
#include <linux/delay.h>

#include "ax_net.h"
#include "ax_lwip.h"

struct net_dev *ax_lwip_dev_get(const char *port_arg)
{
	struct net_dev *dev = ax_eth_port_get(simple_strtoul(port_arg, NULL, 0));

	if (!dev)
		printf("port %s: no such port, or HCP probe failed\n", port_arg);
	return dev;
}

uint ax_lwip_dev_port(struct net_dev *dev)
{
	return dev->port;
}

void ax_lwip_dev_hwaddr(struct net_dev *dev, u8 mac[6])
{
	memcpy(mac, dev->enetaddr, ARP_HLEN);
}

int ax_lwip_dev_send(struct net_dev *dev, void *buf, int len)
{
	return ax_eth_send(dev, buf, len);
}

int ax_lwip_dev_recv(struct net_dev *dev, u8 **pkt)
{
	return ax_eth_recv(dev, 0, pkt);
}

void ax_lwip_dev_free(struct net_dev *dev, u8 *pkt, int len)
{
	ax_eth_free_pkt(dev, pkt, len);
}

int ax_lwip_dev_wait(struct net_dev *dev, uint timeout_ms)
{
	int ret = ax_eth_wait_rx(dev, timeout_ms);

	if (ret == -ENOSYS)	/* driver without an RX interrupt */
		mdelay(1);
	return ret;
}

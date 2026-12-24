/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * lwIP port for the HCP ports: one netif per port on top of ax_eth_send() /
 * ax_eth_recv(); the RX interrupt wakes ax_lwip_poll(). IPv4 only, static
 * address, mask 255.255.255.0, optional gateway.
 *
 * No lwIP and no ax_net.h type in here: ax_net.h includes U-Boot's net.h,
 * which clashes with lwIP's headers. ax_lwip_dev.c is the only file that
 * touches struct net_dev, ax_lwip.c / ax_*_cli.c only see lwIP.
 */
#ifndef __AX_LWIP_H
#define __AX_LWIP_H

#include <linux/types.h>

struct net_dev;
struct netif;

/* ---- ax_lwip_dev.c: the port API, without lwIP headers ---- */
struct net_dev *ax_lwip_dev_get(const char *port_arg);	/* NULL: message printed */
uint ax_lwip_dev_port(struct net_dev *dev);
void ax_lwip_dev_hwaddr(struct net_dev *dev, u8 mac[6]);
int ax_lwip_dev_send(struct net_dev *dev, void *buf, int len);
int ax_lwip_dev_recv(struct net_dev *dev, u8 **pkt);	/* > 0 length, 0 none */
void ax_lwip_dev_free(struct net_dev *dev, u8 *pkt, int len);
int ax_lwip_dev_wait(struct net_dev *dev, uint timeout_ms);	/* RX irq or timeout */

/* ---- ax_lwip.c ---- */
/* (Re)create the netif of a started port with the dotted IP and gateway (NULL: none); 0 or -errno */
int ax_lwip_up(struct net_dev *dev, const char *ip, const char *gw);
/* netif of the port; NULL if 'ax_net start' was given no IP */
struct netif *ax_lwip_netif(struct net_dev *dev);
/* Print one line per frame lwIP sends / receives (ethertype, IP proto, TCP ports and flags) */
void ax_lwip_debug(bool on);
/*
 * One turn of the stack: feed the received frames to lwIP, run its timers,
 * then sleep up to wait_ms for the RX interrupt (0: do not sleep).
 */
void ax_lwip_poll(struct net_dev *dev, uint wait_ms);

#endif /* __AX_LWIP_H */

// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_NET_H
#define __AX_NET_H

#include <linker_lists.h>
#include <net.h>
#include <linux/errno.h>
#include <linux/types.h>

struct ax_eth_ops;
struct ax_eth_ctrl;

typedef enum {
	AX_PHY_INTERFACE_MODE_NA, /* don't touch */
	AX_PHY_INTERFACE_MODE_INTERNAL,
	AX_PHY_INTERFACE_MODE_MII,
	AX_PHY_INTERFACE_MODE_GMII,
	AX_PHY_INTERFACE_MODE_SGMII,
	AX_PHY_INTERFACE_MODE_RMII,
	AX_PHY_INTERFACE_MODE_RGMII,
	AX_PHY_INTERFACE_MODE_RGMII_ID,
	AX_PHY_INTERFACE_MODE_RGMII_RXID,
	AX_PHY_INTERFACE_MODE_RGMII_TXID,
	AX_PHY_INTERFACE_MODE_RTBI,
	AX_PHY_INTERFACE_MODE_XGMII,
    AX_PHY_INTERFACE_MODE_100BASEX,
	AX_PHY_INTERFACE_MODE_1000BASEX,
	AX_PHY_INTERFACE_MODE_2500BASEX,
	AX_PHY_INTERFACE_MODE_5GBASER,
	AX_PHY_INTERFACE_MODE_RXAUI,
	AX_PHY_INTERFACE_MODE_XAUI,
	AX_PHY_INTERFACE_MODE_10GBASER,
	AX_PHY_INTERFACE_MODE_USXGMII,
	AX_PHY_INTERFACE_MODE_NCSI,
	AX_PHY_INTERFACE_MODE_MAX,
} ax_phy_interface_t;

#define AX_MDIO_DEVAD_NONE (-1)

struct net_dev {
	const struct ax_eth_ops *ops;
	struct ax_eth_ctrl *ctrl;	/* owning controller (HCP); NULL for a caller-owned net_dev */
	u32 port;
	unsigned char enetaddr[ARP_HLEN];
	ax_phy_interface_t phy_interface;
	int max_speed;
	void *priv_pdata;
};

struct ax_eth_ops {
	int (*probe)(struct ax_eth_ctrl *c);	/* once, on first use; optional; may fill c->ports[] */
	int (*start)(struct net_dev *port);
	int (*send)(struct net_dev *port, void *packet, int length);
	int (*recv)(struct net_dev *port, int flags, uchar **packetp);
	/* optional: sleep until the RX interrupt fires or timeout_ms; 1 = frame pending, 0 = timeout */
	int (*wait_rx)(struct net_dev *port, uint timeout_ms);
	int (*free_pkt)(struct net_dev *port, uchar *packet, int length);
	void (*stop)(struct net_dev *port);
	int (*mcast)(struct net_dev *port, const u8 *enetaddr, int join);
	int (*write_hwaddr)(struct net_dev *port);
	int (*read_rom_hwaddr)(struct net_dev *port);
	int (*set_promisc)(struct net_dev *port, bool enable);
	int (*get_sset_count)(struct net_dev *port);
	void (*get_strings)(struct net_dev *port, u8 *data);
	void (*get_stats)(struct net_dev *port, u64 *data);
};

static inline int ax_eth_start(struct net_dev *port)
{
	if (!port || !port->ops || port->ops->start == NULL) return -ENOSYS;

	return port->ops->start(port);
}

static inline int ax_eth_send(struct net_dev *port, void *packet, int length)
{
	if (!port || !port->ops || port->ops->send == NULL) return -ENOSYS;

	return port->ops->send(port, packet, length);
}

static inline int ax_eth_recv(struct net_dev *port, int flags, uchar **packetp)
{
	if (!port || !port->ops || port->ops->recv == NULL) return -ENOSYS;

	return port->ops->recv(port, flags, packetp);
}

static inline int ax_eth_wait_rx(struct net_dev *port, uint timeout_ms)
{
	if (!port || !port->ops || port->ops->wait_rx == NULL) return -ENOSYS;

	return port->ops->wait_rx(port, timeout_ms);
}

static inline int ax_eth_free_pkt(struct net_dev *port, uchar *packet,
				  int length)
{
	if (!port || !port->ops || port->ops->free_pkt == NULL) return -ENOSYS;

	return port->ops->free_pkt(port, packet, length);
}

static inline void ax_eth_stop(struct net_dev *port)
{
	if (!port || !port->ops || port->ops->stop == NULL) return;

	port->ops->stop(port);
}

static inline int ax_eth_mcast(struct net_dev *port,
			       const u8 *enetaddr, int join)
{
	if (!port || !port->ops || port->ops->mcast == NULL) return -ENOSYS;

	return port->ops->mcast(port, enetaddr, join);
}

static inline int ax_eth_write_hwaddr(struct net_dev *port)
{
	if (!port || !port->ops || port->ops->write_hwaddr == NULL) return -ENOSYS;

	return port->ops->write_hwaddr(port);
}

static inline int ax_eth_read_rom_hwaddr(struct net_dev *port)
{
	if (!port || !port->ops || port->ops->read_rom_hwaddr == NULL) return -ENOSYS;

	return port->ops->read_rom_hwaddr(port);
}

static inline int ax_eth_set_promisc(struct net_dev *port, bool enable)
{
	if (!port || !port->ops || port->ops->set_promisc == NULL) return -ENOSYS;

	return port->ops->set_promisc(port, enable);
}

static inline int ax_eth_get_sset_count(struct net_dev *port)
{
	if (!port || !port->ops || port->ops->get_sset_count == NULL) return -ENOSYS;

	return port->ops->get_sset_count(port);
}

static inline void ax_eth_get_strings(struct net_dev *port, u8 *data)
{
	if (!port || !port->ops || port->ops->get_strings == NULL) return;

	port->ops->get_strings(port, data);
}

static inline void ax_eth_get_stats(struct net_dev *port, u64 *data)
{
	if (!port || !port->ops || port->ops->get_stats == NULL) return;

	port->ops->get_stats(port, data);
}

/*
 * Controller model: the SoC has one Ethernet controller block (HCP) that
 * owns all the ports. The SoC map describes the controller (one desc, with
 * its port count); the vendor driver allocates and fills the ports when the
 * controller is probed. A global port number counts the ports of the
 * controllers in id order (HCP: 0 = XGMII, 1..4 = SGMII).
 */
struct ax_eth_driver {
	const char *name;
	const struct ax_eth_ops *ops;	/* shared by every port of the controller */
	size_t priv_size;		/* allocated per controller */
};

/* One per controller, from the SoC map (data only). */
struct ax_eth_desc {
	uint id;
	phys_addr_t base;
	phys_addr_t phy;
	int irq;			/* 0: none / unknown */
	const char *pinmux;		/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	uint nports;
	const struct ax_eth_driver *drv;
};

/* Runtime controller instance; the ports are allocated in ax_eth_ctrl_get() */
struct ax_eth_ctrl {
	const struct ax_eth_desc *desc;
	void __iomem *base;
	void __iomem *phy;
	void *priv;			/* vendor state */
	struct net_dev *ports;		/* desc->nports entries, port = local index */
	bool probed;
};

#define AX_ETH_MAX	2

#define AX_ETH_DESC(_id, _base, _phy, _irq, _pinmux, _clk, _nports, _drv)	\
	ll_entry_declare(struct ax_eth_desc, eth_##_id, ax_eth_desc) = {	\
		.id = (_id), .base = (_base), .phy = (_phy), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk),		\
		.nports = (_nports), .drv = (_drv),			\
	}

const struct ax_eth_desc *ax_eth_find_desc(uint id);	/* NULL: no such controller */
struct ax_eth_ctrl *ax_eth_ctrl_get(uint id);		/* probes on first use; NULL on failure */
struct net_dev *ax_eth_port_get(uint port);		/* global port; NULL: unmapped / probe failed */
int ax_eth_bind(struct net_dev *dev, uint port);	/* caller-owned net_dev: sets dev->ops only; -ENODEV if unmapped */
int ax_eth_list(void);					/* print id -> driver map */

struct ax_ethernet_hdr {
	u8		et_dest[ARP_HLEN];	/* Destination node	*/
	u8		et_src[ARP_HLEN];	/* Source node		*/
	u16		et_protlen;		/* Protocol or length	*/
} __packed;

#define AX_PKTSIZE  1522
#define AX_PKTSIZE_ALIGN		1536

/* Ethernet header size */
#define AX_ETHER_HDR_SIZE	(sizeof(struct ax_ethernet_hdr))

static inline void ax_net_random_ethaddr(uchar *addr)
{
	int i;
	unsigned int seed;

	for (i = 0; i < 6; i++) {
        seed = get_ticks();
        seed ^= (seed << 13);
        seed ^= (seed >> 17);
        seed ^= (seed << 5);
		addr[i] = seed;
    }

	addr[0] &= 0xfe;	/* clear multicast bit */
	addr[0] |= 0x02;	/* set local assignment bit (IEEE802) */
}

static inline int ax_is_zero_ethaddr(const u8 *addr)
{
	return !(addr[0] | addr[1] | addr[2] | addr[3] | addr[4] | addr[5]);
}

static inline int ax_is_multicast_ethaddr(const u8 *addr)
{
	return 0x01 & addr[0];
}

static inline int ax_is_broadcast_ethaddr(const u8 *addr)
{
	return (addr[0] & addr[1] & addr[2] & addr[3] & addr[4] & addr[5]) ==
		0xff;
}

static inline int ax_is_valid_ethaddr(const u8 *addr)
{
	/* FF:FF:FF:FF:FF:FF is a multicast address so we don't need to
	 * explicitly check for it here. */
	return !ax_is_multicast_ethaddr(addr) && !is_zero_ethaddr(addr);
}

#endif /* __AX_NET_H */

// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * ax_net: bring-up test of the Axiado HCP Ethernet controller driver
 * (axiado_hcp.c): probe it, start a port, scan its MDIO bus for PHYs.
 */

#include <command.h>
#include <stdio.h>
#include <console.h>
#include <malloc.h>
#include <time.h>
#include <vsprintf.h>
#include <linux/delay.h>
#include <linux/string.h>
#include "ax_net.h"
#include "ax_phy.h"
#include "axiado_hcp.h"
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
#include "eip_api.h"
#endif
#include "shim_platform.h"
#ifdef CONFIG_AX_NET_LWIP
#include "ax_lwip.h"
#endif

#define HCP_CTRL_ID	0	/* HCP is controller 0 in the SoC eth map */
#define HCP_MDIO_BUS	0	/* registered by shim_subsystem_init() */
#define HCP_PHY_ADDRS	32

static int do_ax_net_probe(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	struct ax_eth_ctrl *c = ax_eth_ctrl_get(HCP_CTRL_ID);

	if (!c) {
		printf("HCP probe failed: no controller in this SoC map, or driver probe error\n");
		return CMD_RET_FAILURE;
	}

	printf("HCP probed: driver=%s ports=%u\n", c->desc->drv->name,
	       c->desc->nports);

	return CMD_RET_SUCCESS;
}

/* Scan every PHY address of the HCP MDIO bus; the bus phy_mask filters them */
static int do_ax_net_scan(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	struct ax_phy_dev phy;
	int addr, found = 0, ret;

	if (!ax_eth_ctrl_get(HCP_CTRL_ID)) {
		printf("HCP not probed: run 'ax_net probe' first\n");
		return CMD_RET_FAILURE;
	}

	for (addr = 0; addr < HCP_PHY_ADDRS; addr++) {
		ret = ax_phy_connect(&phy, HCP_MDIO_BUS, addr,
				     AX_PHY_INTERFACE_MODE_SGMII);
		if (ret == -ENODEV)
			continue;	/* not in phy_mask, or nothing answers */
		if (ret) {
			printf("PHY addr %2d: error %d\n", addr, ret);
			continue;
		}
		found++;
		printf("PHY addr %2d: id=0x%08x  %s\n", addr, phy.phy_id,
		       phy.drv->name);
	}

	printf("%d PHY found on MDIO bus %d\n", found, HCP_MDIO_BUS);

	return found ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/*
 * Port rules: port 0 is the XGMII MAC (10G only); ports 1..4 are SGMII MACs
 * at 100M (RMII, or NC-SI: RMII without a PHY) or 1G (SGMII).
 */
static int hcp_set_speed(struct net_dev *dev, const char *s)
{
	if (!strcmp(s, "10g") || !strcmp(s, "10000")) {
		dev->max_speed = SPEED_10000;
		dev->phy_interface = AX_PHY_INTERFACE_MODE_XGMII;
	} else if (!strcmp(s, "1g") || !strcmp(s, "1000")) {
		dev->max_speed = SPEED_1000;
		dev->phy_interface = AX_PHY_INTERFACE_MODE_SGMII;
	} else if (!strcmp(s, "100m") || !strcmp(s, "100")) {
		dev->max_speed = SPEED_100;
		dev->phy_interface = AX_PHY_INTERFACE_MODE_RMII;
	} else if (!strcmp(s, "ncsi")) {
		/* NC-SI: MAC to MAC over RMII, 100M, no PHY */
		dev->max_speed = SPEED_100;
		dev->phy_interface = AX_PHY_INTERFACE_MODE_NCSI;
	} else if (!strcmp(s, "lo")) {
        if (dev->port == 0)
            dev->max_speed = SPEED_10000;
        else
            dev->max_speed = SPEED_1000;

		dev->phy_interface = AX_PHY_INTERFACE_MODE_INTERNAL;
	} else {
		return -EINVAL;
	}

	if ((dev->port == 0) != (dev->max_speed == SPEED_10000))
		return -EINVAL;

	return 0;
}

/* start <port> <speed> [ip [gw]]: configure the port for that speed and start its MAC; ip/gw: lwIP address and gateway, mask 255.255.255.0 */
static int do_ax_net_start(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	struct net_dev *dev;
	int ret;

	if (argc < 3)
		return CMD_RET_USAGE;

	dev = ax_eth_port_get(simple_strtoul(argv[1], NULL, 0));
	if (!dev) {
		printf("port %s: no such port, or HCP probe failed\n", argv[1]);
		return CMD_RET_FAILURE;
	}

	if (hcp_set_speed(dev, argv[2])) {
		printf("port %u: speed '%s' not valid (port 0: 10g; ports 1-4: 100m, 1g, ncsi)\n",
		       dev->port, argv[2]);
		return CMD_RET_FAILURE;
	}

	ret = ax_eth_start(dev);
	if (ret) {
		printf("port %u start failed (%d)%s\n", dev->port, ret,
		       ret == -ENOSYS ? ": driver has no start op" : "");
		return CMD_RET_FAILURE;
	}

	printf("port %u started: speed=%s interface=%d\n", dev->port, argv[2],
	       dev->phy_interface);

	if (argc > 3) {
#ifdef CONFIG_AX_NET_LWIP
		if (ax_lwip_up(dev, argv[3], argc > 4 ? argv[4] : NULL))
			return CMD_RET_FAILURE;
#else
		printf("IP ignored: CONFIG_AX_NET_LWIP is off\n");
#endif
	}

	return CMD_RET_SUCCESS;
}

/*
 * send / recv: raw frames through ax_eth_send()/ax_eth_recv() on a port
 * started with 'ax_net start'.
 */
#define HCP_DEF_FRAME_LEN	64
#define HCP_MIN_FRAME_LEN	60	/* without FCS */
#define HCP_MAX_FRAME_LEN	1514
#define HCP_ETYPE_TEST		0x88b5	/* IEEE local experimental */
#define HCP_RECV_DEF_TIMEOUT_S	10
#define HCP_RX_POLL_MS		10

struct hcp_eth {
	u8 dst[ARP_HLEN];
	u8 src[ARP_HLEN];
	__be16 type;
} __packed;

static const u8 hcp_bcast[ARP_HLEN] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };

static struct net_dev *hcp_port_arg(const char *s)
{
	struct net_dev *dev = ax_eth_port_get(simple_strtoul(s, NULL, 0));

	if (!dev)
		printf("port %s: no such port, or HCP probe failed\n", s);
	return dev;
}

/* poll one frame; > 0 length, 0 none, -EINTR on Ctrl+C */
static int hcp_poll(struct net_dev *dev, uchar **pkt)
{
	int len;

	if (ctrlc())
		return -EINTR;
	len = ax_eth_recv(dev, 0, pkt);
	if (len <= 0)
		mdelay(HCP_RX_POLL_MS);
	return len < 0 ? 0 : len;
}

static void hcp_print_frame(const uchar *pkt, int len)
{
	const struct hcp_eth *e = (const void *)pkt;

	printf("frame: len=%d dst=%pM src=%pM type=0x%04x\n", len, e->dst,
	       e->src, ntohs(e->type));
}

/* send <port> [len] [count]: broadcast test frames (ethertype 0x88b5) */
static int do_ax_net_send(struct cmd_tbl *cmdtp, int flag,
			  int argc, char *const argv[])
{
	struct net_dev *dev;
	uchar frame[HCP_MAX_FRAME_LEN] = { };
	struct hcp_eth *e = (void *)frame;
	ulong len = HCP_DEF_FRAME_LEN, count = 1, i;
	int ret;

	if (argc < 2)
		return CMD_RET_USAGE;
	dev = hcp_port_arg(argv[1]);
	if (!dev)
		return CMD_RET_FAILURE;
	if (argc > 2)
		len = simple_strtoul(argv[2], NULL, 0);
	if (argc > 3)
		count = simple_strtoul(argv[3], NULL, 0);
	if (len < HCP_MIN_FRAME_LEN || len > HCP_MAX_FRAME_LEN || !count) {
		printf("len must be %d-%d, count >= 1\n", HCP_MIN_FRAME_LEN,
		       HCP_MAX_FRAME_LEN);
		return CMD_RET_FAILURE;
	}

	memcpy(e->dst, hcp_bcast, ARP_HLEN);
	memcpy(e->src, dev->enetaddr, ARP_HLEN);
	e->type = htons(HCP_ETYPE_TEST);

	for (i = 0; i < count; i++) {
		memset(frame + sizeof(*e), 0, len - sizeof(*e));
		frame[sizeof(*e)] = i >> 8;
		frame[sizeof(*e) + 1] = i;	/* frame counter */
		ret = ax_eth_send(dev, frame, len);
		if (ret < 0) {
			printf("send %lu failed (%d)\n", i, ret);
			return CMD_RET_FAILURE;
		}
		if (ctrlc())
			break;
	}
	printf("sent %lu frame(s) of %lu bytes on port %u\n", i, len,
	       dev->port);

	return CMD_RET_SUCCESS;
}

/* recv <port> [timeout_s] [count]: wait for frames and print them */
static int do_ax_net_recv(struct cmd_tbl *cmdtp, int flag,
			  int argc, char *const argv[])
{
	struct net_dev *dev;
	ulong timeout_s = HCP_RECV_DEF_TIMEOUT_S, count = 1, got = 0;
	ulong start = get_timer(0);
	uchar *pkt;
	int len;

	if (argc < 2)
		return CMD_RET_USAGE;
	dev = hcp_port_arg(argv[1]);
	if (!dev)
		return CMD_RET_FAILURE;
	if (argc > 2)
		timeout_s = simple_strtoul(argv[2], NULL, 0);
	if (argc > 3)
		count = simple_strtoul(argv[3], NULL, 0);

	while (got < count && get_timer(start) < timeout_s * 1000) {
		len = hcp_poll(dev, &pkt);
		if (len == -EINTR)
			break;
		if (len <= 0)
			continue;
		hcp_print_frame(pkt, len);
		ax_eth_free_pkt(dev, pkt, len);
		got++;
	}
	printf("received %lu frame(s) on port %u\n", got, dev->port);

	return got ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

#define HCP_LB_RX_TIMEOUT_MS	1000
#define HCP_LB_FCS_LEN		4	/* MAC forwards the FCS on RX (CRC_FWD) */
/* drop frames already queued in the RX FIFO */
static void hcp_rx_drain(struct net_dev *dev)
{
	uchar *pkt;
	int len;

	while ((len = ax_eth_recv(dev, 0, &pkt)) > 0)
		ax_eth_free_pkt(dev, pkt, len);
}

/* Send one frame and look for it coming back; 0 = match, <0 = error/mismatch */
static int hcp_lb_one(struct net_dev *dev, const uchar *tx, int len)
{
	ulong start = get_timer(0);
	uchar *pkt;
	int rx, i;

	if (ax_eth_send(dev, (void *)tx, len) < 0)
		return -EIO;

	while (get_timer(start) < HCP_LB_RX_TIMEOUT_MS) {
		rx = hcp_poll(dev, &pkt);
		if (rx == -EINTR)
			return rx;
		if (rx <= 0)
			continue;

		/* the FCS may or may not come with the frame */
		if (rx != len && rx != len + HCP_LB_FCS_LEN) {
			printf("  length mismatch: sent %d, got %d\n", len, rx);
			ax_eth_free_pkt(dev, pkt, rx);
			return -EBADMSG;
		}
		for (i = 0; i < len && pkt[i] == tx[i]; i++)
			;
		if (i < len)
			printf("  data mismatch at byte %d: sent 0x%02x, got 0x%02x\n",
			       i, tx[i], pkt[i]);
		ax_eth_free_pkt(dev, pkt, rx);
		return i < len ? -EBADMSG : 0;
	}

	printf("  no frame received within %d ms\n", HCP_LB_RX_TIMEOUT_MS);
	return -ETIMEDOUT;
}

/*
 * loopback <port> [len] [count]: external PHY (Realtek/Marvell/DP83822)
 * loopback, send count frames, compare each one with what came back
 */
static int do_ax_net_loopback(struct cmd_tbl *cmdtp, int flag,
			      int argc, char *const argv[])
{
	struct net_dev *dev;
	struct ax_phy_dev *phy;
	uchar tx[HCP_MAX_FRAME_LEN];
	struct hcp_eth *e = (void *)tx;
	ulong len = HCP_DEF_FRAME_LEN, count = 10, i, j, pass = 0;
	bool pcs_an_off, internal;
	int speed, ret;

	if (argc < 2)
		return CMD_RET_USAGE;
	dev = hcp_port_arg(argv[1]);
	if (!dev)
		return CMD_RET_FAILURE;
	if (argc > 2)
		len = simple_strtoul(argv[2], NULL, 0);
	if (argc > 3)
		count = simple_strtoul(argv[3], NULL, 0);
	if (len < HCP_MIN_FRAME_LEN || len > HCP_MAX_FRAME_LEN || !count) {
		printf("len must be %d-%d, count >= 1\n", HCP_MIN_FRAME_LEN,
		       HCP_MAX_FRAME_LEN);
		return CMD_RET_FAILURE;
	}
	if (dev->port >= MAX_MAC_CNT) {
		printf("port %u: no such HCP port\n", dev->port);
		return CMD_RET_FAILURE;
	}

	/* 'start <port> lo': MAC internal loopback, no PHY */
	internal = dev->phy_interface == AX_PHY_INTERFACE_MODE_INTERNAL;
	phy = &((struct axiado_hcp *)dev->ctrl->priv)->mac_cfg[dev->port].phy;
	if (!internal && !phy->drv) {
		printf("port %u: no PHY, run 'ax_net start %u <1g|100m>' first\n",
		       dev->port, dev->port);
		return CMD_RET_FAILURE;
	}
	speed = dev->max_speed;

	/* Marvell: the PCS cannot auto-negotiate with a PHY in loopback */
	pcs_an_off = dev->phy_interface == AX_PHY_INTERFACE_MODE_SGMII &&
		     !strncmp(phy->drv->name, "Marvell", 7);

	if (pcs_an_off)
		shim_sgmii_set_an(dev->port, false);

	printf("port %u: %s loopback at %d Mb/s\n", dev->port,
	       internal ? "MAC internal" : phy->drv->name, speed);
	ret = internal ? 0 : ax_phy_loopback(phy, true, speed);
	if (ret) {
		printf("PHY loopback enable failed (%d)\n", ret);
		goto out;
	}
    mdelay(50);

	memcpy(e->dst, hcp_bcast, ARP_HLEN);
	memcpy(e->src, dev->enetaddr, ARP_HLEN);
	e->type = htons(HCP_ETYPE_TEST);
	hcp_rx_drain(dev);

	for (i = 0; i < count; i++) {
		for (j = sizeof(*e); j < len; j++)
			tx[j] = (j * 7 + i) & 0xff;	/* differs per frame and offset */
		ret = hcp_lb_one(dev, tx, len);
		if (ret == -EINTR)
			break;
		if (ret)
			printf("frame %lu FAIL (%d)\n", i, ret);
		else
			pass++;
	}

	if (!internal)
		ax_phy_loopback(phy, false, speed);
out:
	if (pcs_an_off)
		shim_sgmii_set_an(dev->port, true);
	hcp_rx_drain(dev);

	printf("loopback port %u: %lu/%lu frames of %lu bytes matched: %s\n",
	       dev->port, pass, count, len, pass == count ? "PASS" : "FAIL");

	return pass == count ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* link <port>: wait for the PHY link of a started port, print link / speed / duplex */
static int do_ax_net_link(struct cmd_tbl *cmdtp, int flag,
			  int argc, char *const argv[])
{
	struct net_dev *dev;
	struct axiado_hcp *hcp;
	struct ax_phy_dev *phy;
	int ret;

	if (argc < 2)
		return CMD_RET_USAGE;
	dev = hcp_port_arg(argv[1]);
	if (!dev)
		return CMD_RET_FAILURE;

	hcp = dev->ctrl->priv;
	phy = &hcp->mac_cfg[dev->port].phy;
	if (!phy->drv) {
		printf("port %u: no PHY (not started, or internal loopback)\n", dev->port);
		return CMD_RET_FAILURE;
	}

	ret = ax_phy_startup(phy);
	if (ret)
		printf("port %u: PHY %s startup failed (%d)\n", dev->port,
		       phy->drv->name, ret);

	printf("port %u: PHY %s: link %s, %d Mb/s, %s duplex\n", dev->port,
	       phy->drv->name, phy->link ? "up" : "down", phy->speed,
	       phy->duplex == DUPLEX_FULL ? "full" : "half");

	return phy->link ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* stats <port>: print every counter of the port (count -> strings -> stats) */
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
/* dump <on|off>: print every frame the EIP RDR delivers (descriptor + payload) */
static int do_ax_net_dump(struct cmd_tbl *cmdtp, int flag,
			  int argc, char *const argv[])
{
	if (argc == 2 && !strcmp(argv[1], "status")) {
		eip_print_status();
		return CMD_RET_SUCCESS;
	}
	if (argc != 2 || (strcmp(argv[1], "on") && strcmp(argv[1], "off")))
		return CMD_RET_USAGE;

	eip_rx_dump_set(!strcmp(argv[1], "on"));
	return CMD_RET_SUCCESS;
}
#endif

static int do_ax_net_stats(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	struct net_dev *dev;
	u8 *names;
	u64 *vals;
	int i, n;

	if (argc < 2)
		return CMD_RET_USAGE;
	dev = hcp_port_arg(argv[1]);
	if (!dev)
		return CMD_RET_FAILURE;

	n = ax_eth_get_sset_count(dev);
	if (n <= 0) {
		printf("port %u: no statistics (%d)\n", dev->port, n);
		return CMD_RET_FAILURE;
	}

	names = calloc(n, ETH_GSTRING_LEN);
	vals = calloc(n, sizeof(*vals));
	if (!names || !vals) {
		free(names);
		free(vals);
		return CMD_RET_FAILURE;
	}

	ax_eth_get_strings(dev, names);
	ax_eth_get_stats(dev, vals);
	printf("port %u statistics:\n", dev->port);
	for (i = 0; i < n; i++)
		printf("  %-20s %llu\n", names + i * ETH_GSTRING_LEN,
		       (unsigned long long)vals[i]);

	free(names);
	free(vals);

	return CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_net,
	"probe - probe the HCP controller (maps CSR/PHY, registers MDIO bus 0)\n"
	"ax_net start <port> <10g|1g|100m|ncsi> [ip [gw]] - start a MAC (port 0 = 10g; ports 1-4 = 1g/100m; ncsi = RMII MAC to MAC, no PHY, ports 1-2); ip/gw: address and gateway for ax_ping/ax_iperf, mask 255.255.255.0\n"
	"ax_net scan - scan the HCP MDIO bus for PHYs\n"
	"ax_net send <port> [len] [count] - send broadcast test frames (type 0x88b5), len 60-1514\n"
	"ax_net recv <port> [timeout_s] [count] - wait for frames and print them (default 10 s, 1 frame)\n"
	"ax_net loopback <port> [len] [count] - external PHY (or MAC internal after 'start <port> lo') loopback: send frames, compare what comes back (default 64 bytes, 10 frames)\n"
	"ax_net link <port> - PHY link, speed and duplex of a started port (waits for auto-negotiation)\n"
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
	"ax_net dump <on|off|status> - EIP datapath: print every received frame, or the ring/engine state\n"
#endif
	"ax_net stats <port> - print the shim and MAC RX/TX counters\n");

U_BOOT_CMD_WITH_SUBCMDS(ax_net, "Axiado HCP Ethernet controller test", ax_net_help_text,
	U_BOOT_SUBCMD_MKENT(probe, 1, 1, do_ax_net_probe),
	U_BOOT_SUBCMD_MKENT(start, 5, 1, do_ax_net_start),
	U_BOOT_SUBCMD_MKENT(scan, 1, 1, do_ax_net_scan),
	U_BOOT_SUBCMD_MKENT(send, 4, 1, do_ax_net_send),
	U_BOOT_SUBCMD_MKENT(recv, 4, 1, do_ax_net_recv),
	U_BOOT_SUBCMD_MKENT(loopback, 4, 1, do_ax_net_loopback),
	U_BOOT_SUBCMD_MKENT(link, 2, 1, do_ax_net_link),
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
	U_BOOT_SUBCMD_MKENT(dump, 2, 1, do_ax_net_dump),
#endif
	U_BOOT_SUBCMD_MKENT(stats, 2, 1, do_ax_net_stats));

// SPDX-License-Identifier: GPL-2.0+
#include <command.h>
#include <dm.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/types.h>
#include <linux/delay.h>
#include <console.h>
#include <time.h>
#include <net.h>
#include "hcp_main.h"
#include "eth_net.h"

/* Set to 1 to build the EIP-197 path / SGMII port-to-port ping */
#define ETH_CLI_EIP		0
#define ETH_CLI_P2P		0

#if ETH_CLI_EIP
#include "eip197.h"
#endif

/* Port counts per interface; CLI port N is mac_idx N + 1 (XGMII: mac_idx 0) */
#define ETH_CLI_SGMII_PORTS	4
#define ETH_CLI_RMII_PORTS	2
#define ETH_CLI_XGMII_PORTS	1
#define ETH_XGMII_MAC_IDX	0
/* SGMII link retries for one dropped frame before it counts as dropped */
#define ETH_TEST_LINK_RETRY	5
#if ETH_CLI_EIP
/* EIP-197 inline tdest for the XGMII port (1G ports use mac_idx) */
#define ETH_EIP_TDEST_XGMII	5
#endif

/* ===================== Part 1: helper functions ===================== */

static void eth_dev_init(struct net_dev *dev, struct ax_phy_info *info,
			 u8 mac_idx, enum ax_eth_speed speed, int test_ops)
{
	memset(info, 0, sizeof(*info));
	info->phyaddr = INVALID_MAC_IDX;
	info->phy_type = UNKNOWNED_PHY;
	info->opt.eth_run_test_ops = test_ops;

	memset(dev, 0, sizeof(*dev));
	dev->ops = &hcp_eth_ops;
	dev->port = mac_idx ? mac_idx - 1 : 0;
	dev->max_speed = speed;
	dev->priv_pdata = info;
}

static u8 eth_dev_mac_idx(struct net_dev *dev)
{
	return dev->max_speed == AX_ETH_10G ? ETH_XGMII_MAC_IDX : dev->port + 1;
}

/*
 * Send one frame and read it back into rxbuff. With link_retry, a drop
 * (RX timeout or wrong length) runs sgmii_link_try() and sends the same
 * frame again, up to ETH_TEST_LINK_RETRY times. Returns the RX length of
 * the last try, or < 0 on TX failure / RX timeout.
 */
static int eth_test_xfer(struct net_dev *dev, u16 pkt, unsigned char *txbuff,
			 int frame_len, unsigned char *rxbuff, bool link_retry)
{
	u8 mac_idx = eth_dev_mac_idx(dev);
	uchar *rxpkt;
	int rx_len, retry;

	for (retry = 0; ; retry++) {
		if (ax_eth_send(dev, txbuff, frame_len)) {
			printf("frame length mismatch\n");
			return -1;
		}
		rx_len = ax_eth_recv(dev, 0, &rxpkt);
		if (rx_len > 0) {
			memcpy(rxbuff, rxpkt, rx_len);
			ax_eth_free_pkt(dev, rxpkt, rx_len);
		}
		if (rx_len == frame_len || !link_retry ||
		    retry == ETH_TEST_LINK_RETRY)
			return rx_len;

		printf("Packet %d dropped, link retry %d/%d\n", pkt, retry + 1,
		       ETH_TEST_LINK_RETRY);
		sgmii_link_try(mac_idx);
		if (ax_hcp_start_link_up(mac_idx))
			printf("Internal PHY - Link Down after retry %d\n",
			       retry + 1);
	}
}

/*
 * Send txbuff pkt_cnt times and compare every frame read back.
 * Returns 1 when all frames come back unchanged, 0 otherwise.
 */
static int eth_test_traffic_frame(struct net_dev *dev, u16 pkt_cnt,
				  unsigned char *txbuff, int frame_len,
				  bool link_retry)
{
	u8 mac_idx = eth_dev_mac_idx(dev);
	uint16_t i = 0;
	int dropped = 0, mismatched = 0;
	int rx_len;
	unsigned char rxbuff[ETH_TEST_TRAFFIC_MAX_BUFFER] = { 0 };

	for (i = 0; i < pkt_cnt; i++) {
		rx_len = eth_test_xfer(dev, i, txbuff, frame_len, rxbuff,
				       link_retry);
		if (rx_len < 0)
			break;
		if (compare_packets(mac_idx, rxbuff, rx_len, txbuff,
				    frame_len) != 1) {
			if (rx_len != frame_len)
				dropped++;
			else
				mismatched++;
		}
	}
	if (i != pkt_cnt) {
		printf("Traffic test failed. Tx/Rx Stats: Actual/Expected %d\n",
		       pkt_cnt);
		return 0;
	}
	if (dropped || mismatched) {
		printf("Traffic test failed. %d dropped, %d mismatched out of %d\n",
		       dropped, mismatched, pkt_cnt);
		return 0;
	}
	printf("Traffic test passed. Tx/Rx Stats: Actual/Expected %d\n",
	       pkt_cnt);
	return 1;
}

/* Loopback traffic with a test frame (src 02:bb:bb:bb:bb:bb) to dest_mac */
static int eth_test_traffic(struct net_dev *dev, u16 pkt_cnt,
			    unsigned char *dest_mac, bool link_retry)
{
	int frame_len;
	unsigned char txbuff[ETH_TEST_TRAFFIC_MAX_BUFFER] = { 0 };
	unsigned char src_mac[ETH_TEST_MAC_SIZE] = { 0x02, 0xbb, 0xbb,
						     0xbb, 0xbb, 0xbb };

	frame_len = generate_ethernet_packet(txbuff, dest_mac, src_mac,
					     ETH_TEST_TRAFFIC_SIZE);
	return eth_test_traffic_frame(dev, pkt_cnt, txbuff, frame_len,
				      link_retry);
}

/* Build a MAC control (PAUSE) frame of frame_size bytes, returns its length */
static int generate_ethernet_ctrlframe_packet(unsigned char *tx_buffer,
					      unsigned char *dest_mac,
					      unsigned char *src_mac,
					      int frame_size)
{
	int payload_len;

	memcpy(tx_buffer, dest_mac, ETH_TEST_MAC_SIZE);
	memcpy(tx_buffer + ETH_TEST_MAC_SIZE, src_mac, ETH_TEST_MAC_SIZE);
	tx_buffer[12] = (ETHERTYPE_FLOW_CONTROL >> 8) & 0xFF;
	tx_buffer[13] = ETHERTYPE_FLOW_CONTROL & 0xFF;
	tx_buffer[14] = (CTRL_OPCODE >> 8) & 0xFF;
	tx_buffer[15] = CTRL_OPCODE & 0xFF;
	tx_buffer[16] = (CTRL_FRM_PARAMETER >> 8) & 0xFF;
	tx_buffer[17] = CTRL_FRM_PARAMETER & 0xFF;

	payload_len = frame_size - (ETH_PF_HEADER_SIZE + 4);
	memset(tx_buffer + ETH_PF_HEADER_SIZE, 0, payload_len);

	printf("Ethernet control frame generated successfully.\n");
	return payload_len + ETH_PF_HEADER_SIZE;
}

/* Same traffic loop as eth_test_traffic(), but with a MAC control frame */
static int eth_test_traffic_ctrl_frame(struct net_dev *dev, u16 pkt_cnt)
{
	int frame_len;
	unsigned char txbuff[ETH_TEST_TRAFFIC_MAX_BUFFER] = { 0 };
	unsigned char src_mac[ETH_TEST_MAC_SIZE] = { 0x02, 0xbb, 0xbb,
						     0xbb, 0xbb, 0xbb };
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x01, 0x80, 0xC2,
						      0x00, 0x00, 0x01 };

	frame_len = generate_ethernet_ctrlframe_packet(txbuff, dest_mac,
						       src_mac,
						       ETH_TEST_TRAFFIC_SIZE);
	return eth_test_traffic_frame(dev, pkt_cnt, txbuff, frame_len,
				      false);
}

/* Send only, nothing is read back: the MAC drop counters are checked after */
static int eth_test_traffic_drop_events(struct net_dev *dev, u16 pkt_cnt,
					unsigned char *dest_mac)
{
	int status = 1;
	uint16_t i = 0;
	int frame_len;
	unsigned char txbuff[ETH_TEST_TRAFFIC_MAX_BUFFER] = { 0 };
	unsigned char src_mac[ETH_TEST_MAC_SIZE] = { 0x02, 0xbb, 0xbb,
						     0xbb, 0xbb, 0xbb };

	frame_len = generate_ethernet_packet(txbuff, dest_mac, src_mac,
					     ETH_TEST_TRAFFIC_SIZE);

	for (i = 0; i < pkt_cnt; i++) {
		status = 0;
		ax_eth_send(dev, txbuff, frame_len);
	}
	return status;
}

/* Loopback traffic for RMII, src and dest MAC are all zero */
static int eth_test_traffic_rmii(struct net_dev *dev, u16 pkt_cnt,
				 unsigned char *dest_mac)
{
	int frame_len;
	unsigned char txbuff[ETH_TEST_TRAFFIC_MAX_BUFFER] = { 0 };
	unsigned char src_mac[ETH_TEST_MAC_SIZE] = { 0x00, 0x00, 0x00,
						     0x00, 0x00, 0x00 };

	frame_len = generate_ethernet_packet(txbuff, dest_mac, src_mac,
					     ETH_TEST_TRAFFIC_SIZE);
	return eth_test_traffic_frame(dev, pkt_cnt, txbuff, frame_len,
				      false);
}

/* Start the port for the loopback tests; selects the EIP-197 path when enabled */
static int eth_lb_start(struct net_dev *dev)
{
#if ETH_CLI_EIP
	ax_hcp_eip_path(eth_dev_mac_idx(dev), ax_hcp_get_eip());
#endif
	return ax_eth_start(dev);
}

#if ETH_CLI_EIP
/* EIP-197 traffic test: PASS when TX, RX and both EIP contexts count up */
static int eth_eip_traffic(u8 mac_idx)
{
	u8 tdest = mac_idx ? mac_idx : ETH_EIP_TDEST_XGMII;

	return eth_eip_197_test(mac_idx, tdest) == 1;
}
#endif

/* Loopback traffic: EIP-197 test when enabled, plain frames otherwise */
static int eth_lb_traffic(struct net_dev *dev, unsigned char *dest_mac,
			  bool link_retry)
{
#if ETH_CLI_EIP
	if (ax_hcp_get_eip())
		return eth_eip_traffic(eth_dev_mac_idx(dev));
#endif
	return eth_test_traffic(dev, ETH_TEST_DFLT_FRAMES, dest_mac,
				link_retry);
}

/* Common failure exit of every test: tear the link down, report failure */
static int eth_test_fail(struct net_dev *dev)
{
	ax_eth_stop(dev);
	return CMD_RET_FAILURE;
}

/* ======================== Part 2: test cases ======================== */

/* ax_eth sgmii internal: SGMII SerDes near-end loopback, no PHY involved */
static int eth_mac_internal_lb(u8 mac_idx)
{
	int ret;
	struct net_dev dev;
	struct ax_phy_info info;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x01, 0xaa, 0xaa,
						      0xaa, 0xaa, 0xaa };

	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, INTERNAL_PHY_LOOPBACK);

	if (eth_lb_start(&dev) < 0) {
		printf("MAC init failed\n");
		return eth_test_fail(&dev);
	}
#if ETH_CLI_EIP
	if (ax_hcp_get_eip())
		eth_eip_enable_near_end_lb(mac_idx);
	else
#endif
		enable_internal_near_end_lb(mac_idx);
	ret = eth_lb_traffic(&dev, dest_mac, true);
	ax_eth_stop(&dev);

	if (ret) {
		printf("MAC Internal Loopback init successed: %d\n", ret);
		return CMD_RET_SUCCESS;
	}
	printf("MAC Internal Loopback init failed: %d\n", ret);
	return CMD_RET_FAILURE;
}

/*
 * Shared part of the external PHY and RJ45 tests, after ax_eth_start():
 * wait for the SGMII link and run the traffic.
 * Marvell PHY loopback runs with SGMII AN off and without link retry.
 */
static int eth_mac_external_lb(struct net_dev *dev, struct ax_phy_info *info)
{
	u8 mac_idx = eth_dev_mac_idx(dev);
	int ret = 1;
	u8 retry = 3;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x01, 0xaa, 0xaa,
						      0xaa, 0xaa, 0xaa };
	bool marvell_lb = info->phy_type == MARVELL_PHY &&
			  info->opt.eth_run_test_ops == EXTERNAL_PHY_LOOPBACK;

	if (marvell_lb) {
		ax_hcp_start_link_up(mac_idx);
		ret = eth_lb_traffic(dev, dest_mac, false);
		eth_print_mac_counters(mac_idx);
		return ret;
	}
try_again:
	ret = ax_hcp_start_link_up(mac_idx);
	if (ret) {
		printf("Internal PHY - Link Down! (%d)\n", ret);
		retry--;
		if (retry != 0) {
			printf("Internal PHY - Link Retry! %d\n", retry);
			sgmii_link_try(mac_idx);
			goto try_again;
		}
		if (info->phy_type == REALTEK_PHY)
			mdio_disable_realtek_phy_autoneg(mac_idx, info->phyaddr,
							 info->phy_type);
		return 0;
	}
	printf("Internal PHY - Link Up!\n");

	ret = eth_lb_traffic(dev, dest_mac, true);
	eth_print_mac_counters(mac_idx);
	return ret;
}

/* ax_eth sgmii external: frames loop back in the external PHY (PCS loopback) */
static int eth_sgmii_external_phy_lb(u8 mac_idx)
{
	int ret;
	struct net_dev dev;
	struct ax_phy_info info;

	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, EXTERNAL_PHY_LOOPBACK);
	ret = eth_lb_start(&dev);
	if (ret < 0) {
		printf("External PHY init failed: %d\n", ret);
		return eth_test_fail(&dev);
	}
	ret = eth_mac_external_lb(&dev, &info);
	ax_eth_stop(&dev);

	if (ret) {
		printf("External Loopback init successed: %d\n", ret);
		return CMD_RET_SUCCESS;
	}
	printf("External Loopback init failed: %d\n", ret);
	return CMD_RET_FAILURE;
}

/* ax_eth sgmii rj45: frames loop back through an RJ45 loopback plug */
static int eth_sgmii_rj45_lb(u8 mac_idx)
{
	int ret;
	struct net_dev dev;
	struct ax_phy_info info;

	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G,
		     EXTERNAL_PHY_RJ45_LOOPBACK);
	ret = eth_lb_start(&dev);
	if (ret < 0) {
		printf("External PHY init failed: %d\n", ret);
		return eth_test_fail(&dev);
	}

	ret = eth_mac_external_lb(&dev, &info);
	ax_eth_stop(&dev);

	if (ret) {
		printf("RJ45 Loopback init successed: %d\n", ret);
		return CMD_RET_SUCCESS;
	}
	printf("RJ45 Loopback init failed: %d\n", ret);
	return CMD_RET_FAILURE;
}

/* ax_eth rmii external: DP83822 MII loopback, RMII0 = MAC-1, RMII1 = MAC-2 */
static int eth_rmii_external_lb(u8 mac_idx)
{
	int ret;
	struct net_dev dev;
	struct ax_phy_info info;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x00, 0x00, 0x00,
						      0x00, 0x00, 0x00 };

	printf("Start Init: RMII Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_100M, EXTERNAL_PHY_LOOPBACK);
	ret = eth_lb_start(&dev);
	if (ret < 0)
		return CMD_RET_FAILURE;

	ax_hcp_start_link_up(mac_idx);
	mdelay(100);
#if ETH_CLI_EIP
	if (ax_hcp_get_eip())
		ret = eth_eip_traffic(mac_idx);
	else
#endif
		ret = eth_test_traffic_rmii(&dev, ETH_TEST_DFLT_FRAMES,
					    dest_mac);
	eth_print_mac_counters(mac_idx);

	ax_eth_stop(&dev);

	if (ret) {
		printf("RMII External Loopback init successed: %d\n", ret);
		return CMD_RET_SUCCESS;
	}
	printf("RMII External Loopback init failed: %d\n", ret);
	return CMD_RET_FAILURE;
}

/* ax_eth xgmii internal: RXAUI SerDes near-end loopback, no PHY involved */
static int eth_xgmii_internal_lb(u8 port)
{
	int ret;
	struct net_dev dev;
	struct ax_phy_info info;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x01, 0xaa, 0xaa,
						      0xaa, 0xaa, 0xaa };

	printf("Start Init: XGMII Port: %d\n", port - 1);
	eth_dev_init(&dev, &info, ETH_XGMII_MAC_IDX, AX_ETH_10G,
		     INTERNAL_PHY_LOOPBACK);
	eth_lb_start(&dev);
	ax_hcp_start_link_up(ETH_XGMII_MAC_IDX);
	xgmii_enable_near_loopback();
	mdelay(100);

	ret = eth_lb_traffic(&dev, dest_mac, false);
	eth_print_mac_counters(ETH_XGMII_MAC_IDX);

	ax_eth_stop(&dev);

	if (ret) {
		printf("XGMII Internal Loopback passed\n");
		return CMD_RET_SUCCESS;
	}
	printf("XGMII Internal Loopback failed\n");
	return CMD_RET_FAILURE;
}

/* ax_eth xgmii external: 10G PHY PCS loopback over MDIO Clause 45 */
static int eth_xgmii_external_lb(u8 port)
{
	int ret;
	struct net_dev dev;
	struct ax_phy_info info;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x01, 0xaa, 0xaa,
						      0xaa, 0xaa, 0xaa };

	printf("Start Init: XGMII Port: %d\n", port - 1);
	eth_dev_init(&dev, &info, ETH_XGMII_MAC_IDX, AX_ETH_10G,
		     EXTERNAL_PHY_LOOPBACK);
	ret = eth_lb_start(&dev);
	if (ret < 0)
		return CMD_RET_FAILURE;

	ax_hcp_start_link_up(ETH_XGMII_MAC_IDX);

	ret = eth_lb_traffic(&dev, dest_mac, false);
	eth_print_mac_counters(ETH_XGMII_MAC_IDX);

	ax_eth_stop(&dev);

	if (ret) {
		printf("XGMII External Loopback passed\n");
		return CMD_RET_SUCCESS;
	}
	printf("XGMII External Loopback failed\n");
	return CMD_RET_FAILURE;
}

/* Resolve ip_str (or the gateway) with ARP, then send count ICMP echo requests */
static int eth_sgmii_ping(u8 mac_idx, const char *ip_str, int count)
{
	struct eth_net n;
	int ret;

	eth_net_init(&n, mac_idx);
	n.peer_ip = string_to_ip(ip_str);
	if (!n.peer_ip.s_addr)
		return CMD_RET_USAGE;

	if (!((n.peer_ip.s_addr ^ n.ip.s_addr) & n.netmask.s_addr)) {
		n.nexthop_ip = n.peer_ip;
	} else if (n.gw.s_addr) {
		n.nexthop_ip = n.gw;
	} else {
		printf("%pI4 is outside the subnet and no gateway is set\n",
		       &n.peer_ip);
		return CMD_RET_FAILURE;
	}

	printf("PING %pI4 from %pI4 (%pM), port %d\n", &n.peer_ip, &n.ip,
	       n.mac, mac_idx - 1);
	if (n.nexthop_ip.s_addr != n.peer_ip.s_addr)
		printf("via gateway %pI4\n", &n.gw);
	if (eth_net_link_up(mac_idx)) {
		eth_net_link_down(mac_idx);
		return CMD_RET_FAILURE;
	}

	ret = eth_net_run_ping(&n, count);
	eth_print_mac_counters(mac_idx);
	eth_net_link_down(mac_idx);

	return ret;
}

/* Answer ARP requests and ICMP echo requests until Ctrl+C */
static int eth_sgmii_recv(u8 mac_idx)
{
	struct eth_net n;
	ulong start, ms;

	eth_net_init(&n, mac_idx);
	n.verbose = true;

	if (eth_net_link_up(mac_idx)) {
		eth_net_link_down(mac_idx);
		return CMD_RET_FAILURE;
	}

	printf("Answering ARP/ping for %pI4 (%pM) on port %d, Ctrl+C to stop\n",
	       &n.ip, n.mac, mac_idx - 1);
	start = get_timer(0);
	while (!ctrlc())
		eth_net_service(&n);
	ms = get_timer(start);

	printf("Stopped after %lu.%03lu s: %u ARP reply(s), %u ICMP echo reply(s)\n",
	       ms / 1000, ms % 1000, n.arp_replied, n.icmp_replied);
	eth_print_mac_counters(mac_idx);
	eth_net_link_down(mac_idx);
	return CMD_RET_SUCCESS;
}

/* Send frames for seconds and print the TX rate (EIP-197 packets when enabled) */
static int eth_sgmii_speed(u8 mac_idx, int seconds, u32 pkt_len)
{
	struct eth_net n;
	int ret;

	eth_net_init(&n, mac_idx);

#if ETH_CLI_EIP
	ax_hcp_eip_path(mac_idx, ax_hcp_get_eip());
#endif
	if (eth_net_link_up(mac_idx)) {
#if ETH_CLI_EIP
		ax_hcp_eip_path(mac_idx, false);
#endif
		eth_net_link_down(mac_idx);
		return CMD_RET_FAILURE;
	}

#if ETH_CLI_EIP
	if (ax_hcp_get_eip())
		ret = eth_eip197_speed(mac_idx, mac_idx, seconds, pkt_len) ?
		      CMD_RET_FAILURE : CMD_RET_SUCCESS;
	else
#endif
		ret = eth_net_run_speed(&n, seconds);
	eth_net_link_down(mac_idx);

	return ret;
}

#if ETH_CLI_P2P
/* Ping from src_mac to dst_mac of this board, needs a cable between them */
static int eth_sgmii_p2p(u8 src_mac, u8 dst_mac, int count)
{
	struct eth_net src, dst;
	int ret;

	eth_net_init(&src, src_mac);
	eth_net_init(&dst, dst_mac);
	src.other = &dst;
	dst.other = &src;
	src.peer_ip = dst.ip;
	src.nexthop_ip = dst.ip;

	printf("PING %pI4 (%pM), port %d from %pI4 (%pM), port %d\n",
	       &dst.ip, dst.mac, dst_mac - 1, &src.ip, src.mac, src_mac - 1);
	ret = eth_net_link_up(dst_mac);
	if (eth_net_link_up(src_mac) || (ret && eth_net_link_up(dst_mac))) {
		eth_net_link_down(dst_mac);
		eth_net_link_down(src_mac);
		return CMD_RET_FAILURE;
	}

	ret = eth_net_run_ping(&src, count);
	printf("Port %d answered %u ARP request(s), %u ICMP echo request(s)\n",
	       dst_mac - 1, dst.arp_replied, dst.icmp_replied);
	eth_print_mac_counters(src_mac);
	eth_print_mac_counters(dst_mac);
	eth_net_link_down(src_mac);
	eth_net_link_down(dst_mac);

	return ret;
}
#endif

/* ========================= Part 3: monitors ========================= */

/* SGMII AUTO_NEG_MON: cleared before the test, set after the link comes up */
static int eth_mac_auto_neg_mon(u8 mac_idx)
{
	u32 test_result = 1;
	struct net_dev dev;
	struct ax_phy_info info;

	printf("======== SGMII %d - AUTO NEG MON TEST =========\n",
	       mac_idx - 1);
	auto_neg_mon_clear_bit(mac_idx);
	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, INTERNAL_PHY_LOOPBACK);
	if (ax_eth_start(&dev) < 0) {
		printf("MAC init failed\n");
		return eth_test_fail(&dev);
	}
	if (ax_hcp_start_link_up(mac_idx)) {
		printf("Internal PHY - Link Down!\n");
		return eth_test_fail(&dev);
	}
	test_result = eth_auto_neg_mon(mac_idx);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* SGMII_MON and GE_MON: cleared before the test, both set after link up */
static int eth_mac_ge_mon(u8 mac_idx)
{
	u32 test_result = 1;
	struct net_dev dev;
	struct ax_phy_info info;

	printf("======== SGMII %d - GE MON TEST =========\n", mac_idx - 1);
	ge_mon_clear_bit(mac_idx);
	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, INTERNAL_PHY_LOOPBACK);
	if (ax_eth_start(&dev) < 0) {
		printf("MAC init failed\n");
		return eth_test_fail(&dev);
	}
	if (ax_hcp_start_link_up(mac_idx)) {
		printf("Internal PHY - Link Down!\n");
		return eth_test_fail(&dev);
	}
	test_result = eth_ge_mon(mac_idx);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* Broadcast frames over near-end loopback, TX and RX broadcast counters */
static int eth_broadcast_frame(u8 mac_idx)
{
	u32 test_result = 1;
	struct net_dev dev;
	struct ax_phy_info info;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0xFF, 0xFF, 0xFF,
						      0xFF, 0xFF, 0xFF };

	printf("======== SGMII %d - BROADCAST FRAME TEST =========\n",
	       mac_idx - 1);
	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, INTERNAL_PHY_LOOPBACK);
	if (ax_eth_start(&dev) < 0) {
		printf("MAC init failed\n");
		return eth_test_fail(&dev);
	}
	enable_internal_near_end_lb(mac_idx);
	eth_test_traffic(&dev, ETH_TEST_DFLT_FRAMES, dest_mac, false);
	test_result = eth_print_broadcast_counters(mac_idx);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* CRC forwarding: frames over near-end loopback must come back unchanged */
static int eth_crc_fwd(u8 mac_idx)
{
	u32 test_result = 1;
	struct net_dev dev;
	struct ax_phy_info info;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x01, 0xaa, 0xaa,
						      0xaa, 0xaa, 0xaa };

	printf("======== SGMII %d - CRC FORWARDING TEST =========\n",
	       mac_idx - 1);
	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, INTERNAL_PHY_LOOPBACK);
	if (ax_eth_start(&dev) < 0) {
		printf("MAC init failed\n");
		return eth_test_fail(&dev);
	}
	enable_internal_near_end_lb(mac_idx);
	test_result = eth_test_traffic(&dev, ETH_TEST_DFLT_FRAMES, dest_mac,
				       false);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/*
 * MAC control frames over external PHY loopback, with PAUSE_FWD so they
 * reach the host; checks the TX and RX control frame counters
 */
static int eth_ctrl_frame_enable(u8 mac_idx)
{
	int ret, status;
	u32 test_result;
	struct net_dev dev;
	struct ax_phy_info info;
	u32 mac_base = XGMII_MAC_BASE + (mac_idx * MAC_CONFIG_BYTE_CNT);

	printf("======== SGMII %d - CONTROLLER FRAME TEST =========\n",
	       mac_idx - 1);
	printf("Start Init: Port: %d\n", mac_idx - 1);

	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, EXTERNAL_PHY_LOOPBACK);
	ret = ax_eth_start(&dev);
	if (ret < 0) {
		printf("External PHY init failed: %d\n", ret);
		return eth_test_fail(&dev);
	}
	writel(readl(mac_base + R_COMMAND_CONFIG) | MAC_CC_PAUSE_FWD,
	       mac_base + R_COMMAND_CONFIG);
	if (ax_hcp_start_link_up(mac_idx)) {
		printf("Internal PHY - Link Down!\n");
		if (info.phy_type == REALTEK_PHY)
			mdio_disable_realtek_phy_autoneg(mac_idx, info.phyaddr,
							 info.phy_type);
		return eth_test_fail(&dev);
	}
	wait_auto_neg_comple(mac_idx, info.phyaddr, info.phy_type);
	status = eth_test_traffic_ctrl_frame(&dev, ETH_TEST_DFLT_FRAMES);
	if (!status)
		printf("Warning: control frame traffic reported errors\n");
	test_result = eth_print_ctrl_frame_counters(mac_idx);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* Frames to a reserved multicast address must raise the RX drop counter */
static int eth_drop_events(u8 mac_idx)
{
	u32 test_result = 1;
	struct net_dev dev;
	struct ax_phy_info info;
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0x01, 0x80, 0xC2,
						      0x00, 0x00, 0x01 };

	printf("======== SGMII %d - DROP EVENTS TEST =========\n", mac_idx - 1);
	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, INTERNAL_PHY_LOOPBACK);
	if (ax_eth_start(&dev) < 0) {
		printf("MAC init failed\n");
		return eth_test_fail(&dev);
	}
	enable_internal_near_end_lb(mac_idx);
	eth_test_traffic_drop_events(&dev, ETH_TEST_DFLT_FRAMES, dest_mac);
	test_result = eth_print_drop_event_counters(mac_idx);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/*
 * The 88E1512 on MAC-4 generates frames with a bad CRC towards the DUT
 * port; the DUT RX fragments counter must count up
 */
static int eth_mac_fragments_packet(u8 mac_idx)
{
	int ret, retry = 20;
	u32 test_result = 0;
	struct net_dev dev;
	struct ax_phy_info info;
	struct ax_phy_info gen_info = { .phy_type = UNKNOWNED_PHY };
	static unsigned char rxbuff[ETH_TEST_TRAFFIC_MAX_BUFFER];

	printf("======== SGMII %d - Fragments Packets TEST =========\n",
	       mac_idx - 1);
	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, EXTERNAL_PHY_COPPER);

	ax_hcp_mac_init(mac_idx, AX_ETH_1G);
	ret = ax_hcp_phy_init(mac_idx, EXTERNAL_PHY_COPPER, &info,
			      AX_ETH_1G);
	printf("DUT PHY: phyaddr %d, phy_type %d\n", info.phyaddr,
	       info.phy_type);
	if (ret < 0 || info.phy_type == UNKNOWNED_PHY) {
		printf("External PHY init failed: %d\n", ret);
		return eth_test_fail(&dev);
	}
	mac_cfg_jabber_packet(mac_idx);
	while (ax_hcp_start_link_up(mac_idx)) {
		printf("Internal PHY - Link Down!\n");
		if (!retry--) {
			printf("Internal PHY - Link retries exhausted\n");
			return eth_test_fail(&dev);
		}
		printf("Retry Init MAC - PHY: %d\n", retry);
		ax_hcp_phy_init(mac_idx, EXTERNAL_PHY_COPPER, &info,
				AX_ETH_1G);
		ax_hcp_mac_init(mac_idx, AX_ETH_1G);
		mac_cfg_jabber_packet(mac_idx);
	}
	printf("Internal PHY - Link Up!\n");
	mdelay(700);
	ret = ax_hcp_phy_init(4, EXTERNAL_PHY_COPPER, &gen_info,
			      AX_ETH_1G);
	printf("Generator PHY: phyaddr %d, phy_type %d\n",
	       gen_info.phyaddr, gen_info.phy_type);
	if (gen_info.phy_type != MARVELL_PHY) {
		printf("Generator PHY is not 88E1512\n");
		return eth_test_fail(&dev);
	}
	if (ret != 1 ||
	    !wait_auto_neg_comple(mac_idx, info.phyaddr, info.phy_type)) {
		printf("Copper link not ready, packet generator not started\n");
		return eth_test_fail(&dev);
	}
	mdio_phy_88e1512_packet_64bytes_gen(4, gen_info.phyaddr,
					    gen_info.phy_type);
	ingress_packet_error_check(mac_idx, rxbuff, ETH_TEST_TRAFFIC_MAX_BUFFER);
	test_result = eth_print_fragments_counters(mac_idx);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* One frame over external PHY loopback must raise GE_MON and HPI_MON */
static int eth_mac_hpi_mon(u8 mac_idx)
{
	int phy, ret, frame_len;
	u32 test_result = 0;
	struct net_dev dev;
	static unsigned char txbuff[ETH_TEST_TRAFFIC_MAX_BUFFER];
	unsigned char dest_mac[ETH_TEST_MAC_SIZE] = { 0xaa, 0xaa, 0xaa,
						      0xaa, 0xaa, 0xaa };
	unsigned char src_mac[ETH_TEST_MAC_SIZE] = { 0xbb, 0xbb, 0xbb,
						     0xbb, 0xbb, 0xbb };
	struct ax_phy_info info = { 0 };

	printf("======== SGMII %d - HPI MON TEST =========\n", mac_idx - 1);
	printf("Start Init: Port: %d\n", mac_idx - 1);
	eth_dev_init(&dev, &info, mac_idx, AX_ETH_1G, EXTERNAL_PHY_LOOPBACK);
	phy = ax_eth_start(&dev);
	printf("DUT PHY: phyaddr %d, phy_type %d\n", info.phyaddr,
	       info.phy_type);
	if (phy < 0) {
		printf("External PHY init failed: %d\n", phy);
		return eth_test_fail(&dev);
	}
	ret = ax_hcp_start_link_up(mac_idx);
	if (ret) {
		printf("SGMII link down: %d\n", ret);
		return eth_test_fail(&dev);
	}
	if (info.phy_type == REALTEK_PHY) {
		if (!wait_auto_neg_comple(mac_idx, info.phyaddr, info.phy_type))
			return eth_test_fail(&dev);
	}
	if (!irq_hpi_clear_bit(mac_idx)) {
		printf("HPI MON bit clear failed, cannot proceed\n");
		return eth_test_fail(&dev);
	}
	memset(txbuff, 0, sizeof(txbuff));
	frame_len = generate_ethernet_packet(txbuff, dest_mac, src_mac,
					     ETH_TEST_TRAFFIC_SIZE);
	ret = ax_eth_send(&dev, txbuff, frame_len);
	if (ret) {
		printf("Packet send failed: %d/%d\n", ret, frame_len);
		return eth_test_fail(&dev);
	}
	test_result = eth_print_irq_hpi(mac_idx);
	ax_eth_stop(&dev);
	return test_result ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* ================= Part 4: commands, log and results ================= */

/* Result of one port for the summary */
struct udiag_log {
	int result;
	char test_name[64];
};

/* One "ax_eth <if> <cmd> <port|all>" entry; run() takes port + 1 */
struct eth_cli_test {
	const char *cmd;
	const char *name;
	int (*run)(u8 mac_idx);
};

static const struct eth_cli_test eth_rmii_tests[] = {
	{ "external",	"External",		eth_rmii_external_lb },
};

static const struct eth_cli_test eth_xgmii_tests[] = {
	{ "internal",	"Internal",		eth_xgmii_internal_lb },
	{ "external",	"External",		eth_xgmii_external_lb },
};

static const struct eth_cli_test eth_sgmii_tests[] = {
	{ "internal",	"Internal",		eth_mac_internal_lb },
	{ "external",	"External",		eth_sgmii_external_phy_lb },
	{ "rj45",	"RJ45",			eth_sgmii_rj45_lb },
};

static const struct eth_cli_test eth_sgmii_monitors[] = {
	{ "autoneg",	"Auto-Neg",		eth_mac_auto_neg_mon },
	{ "ge",		"GE",			eth_mac_ge_mon },
	{ "broadcast",	"BROADCAST",		eth_broadcast_frame },
	{ "crcfwd",	"CRC FORWARDING",	eth_crc_fwd },
	{ "ctrlframe",	"CONTROLLER FRAME",	eth_ctrl_frame_enable },
	{ "dropevents",	"DROP EVENTS",		eth_drop_events },
	{ "fragments",	"FRAGMENTS",		eth_mac_fragments_packet },
	{ "hpi",	"HPI MON",		eth_mac_hpi_mon },
};

/* Find cmd in a test table, NULL if not there */
static const struct eth_cli_test *eth_find_test(const struct eth_cli_test *tbl,
						int n, const char *cmd)
{
	int i;

	for (i = 0; i < n; i++)
		if (!strcmp(cmd, tbl[i].cmd))
			return &tbl[i];
	return NULL;
}

/* Decimal number in [min, max]; returns 0 or -EINVAL */
static int eth_parse_ulong(const char *str, ulong min, ulong max, ulong *val)
{
	char *endp;

	*val = simple_strtoul(str, &endp, 10);
	if (*endp != '\0' || *val < min || *val > max)
		return -EINVAL;
	return 0;
}

/* Print PASS/FAIL per entry and the overall result */
static int eth_print_summary(const char *title, struct udiag_log *log,
			     int total)
{
	int overall = CMD_RET_SUCCESS;
	int passed = 0;
	int i;

	printf("\n=== %s Summary ===\n", title);
	for (i = 0; i < total; i++) {
		printf("[%s] %s\n",
		       (log[i].result == CMD_RET_SUCCESS) ? "PASS" : "FAIL",
		       log[i].test_name);
		if (log[i].result == CMD_RET_SUCCESS)
			passed++;
		else
			overall = CMD_RET_FAILURE;
	}
	printf("=== Overall: %s (%d/%d passed) ===\n",
	       (overall == CMD_RET_SUCCESS) ? "PASS" : "FAIL", passed, total);

	return overall;
}

/*
 * Run t on port_str, or on ports 0..nports-1 in turn for "all", then print
 * the summary. log_fmt takes (port, t->name), title_fmt takes t->name.
 */
static int eth_run_ports(const struct eth_cli_test *t, const char *port_str,
			 int nports, const char *log_fmt,
			 const char *title_fmt)
{
	struct udiag_log log[ETH_CLI_SGMII_PORTS];
	char title[64];
	ulong port = 0;
	int total = 1;
	int i;

	if (!strcmp(port_str, "all"))
		total = nports;
	else if (eth_parse_ulong(port_str, 0, nports - 1, &port))
		return CMD_RET_USAGE;

	for (i = 0; i < total; i++, port++) {
		log[i].result = t->run(port + 1);
		snprintf(log[i].test_name, sizeof(log[i].test_name), log_fmt,
			 (int)port, t->name);
		mdelay(1000);
	}

	snprintf(title, sizeof(title), title_fmt, t->name);
	return eth_print_summary(title, log, total);
}

/* ax_eth rmii <test> <0|1|all> */
static int eth_cmd_rmii(struct cmd_tbl *cmdtp, int flag,
			int argc, char *const argv[])
{
	const struct eth_cli_test *testcase;

	testcase = eth_find_test(eth_rmii_tests, ARRAY_SIZE(eth_rmii_tests), argv[1]);
	if (!testcase)
		return CMD_RET_USAGE;

	return eth_run_ports(testcase, argv[2], ETH_CLI_RMII_PORTS,
			     "RMII_%d %s Loopback test", "ETH RMII %s Loopback");
}

/* ax_eth xgmii <internal|external> 0 */
static int eth_cmd_xgmii(struct cmd_tbl *cmdtp, int flag,
			 int argc, char *const argv[])
{
	const struct eth_cli_test *testcase;

	testcase = eth_find_test(eth_xgmii_tests, ARRAY_SIZE(eth_xgmii_tests),
				 argv[1]);
	if (!testcase || !strcmp(argv[2], "all"))
		return CMD_RET_USAGE;

	return eth_run_ports(testcase, argv[2], ETH_CLI_XGMII_PORTS,
			     "XGMII_%d %s Loopback test",
			     "ETH XGMII %s Loopback");
}

/* ax_eth sgmii ping <port|all> <ip> [count] */
static int eth_cmd_ping(struct cmd_tbl *cmdtp, int flag,
			int argc, char *const argv[])
{
	struct udiag_log log[ETH_CLI_SGMII_PORTS];
	ulong port = 0, count = 4;
	int total = 1;
	int i;

	if (argc != 3 && argc != 4)
		return CMD_RET_USAGE;
	if (!strcmp(argv[1], "all"))
		total = ETH_CLI_SGMII_PORTS;
	else if (eth_parse_ulong(argv[1], 0, ETH_CLI_SGMII_PORTS - 1, &port))
		return CMD_RET_USAGE;
	if (argc == 4 && eth_parse_ulong(argv[3], 1, ULONG_MAX, &count))
		return CMD_RET_USAGE;

	clear_ctrlc();
	for (i = 0; i < total; i++, port++) {
		log[i].result = eth_sgmii_ping(port + 1, argv[2], count);
		if (log[i].result == CMD_RET_USAGE)
			return CMD_RET_USAGE;
		snprintf(log[i].test_name, sizeof(log[i].test_name),
			 "SGMII_%lu ping %s", port, argv[2]);
		if (had_ctrlc()) {
			total = i + 1;
			break;
		}
		if (total > 1)
			mdelay(1000);
	}
	clear_ctrlc();

	return eth_print_summary("ETH SGMII Ping", log, total);
}

/* ax_eth sgmii recv <port> */
static int eth_cmd_recv(struct cmd_tbl *cmdtp, int flag,
			int argc, char *const argv[])
{
	ulong port;

	if (argc != 2)
		return CMD_RET_USAGE;
	if (eth_parse_ulong(argv[1], 0, ETH_CLI_SGMII_PORTS - 1, &port))
		return CMD_RET_USAGE;

	return eth_sgmii_recv(port + 1);
}

/* ax_eth sgmii speed <port> <seconds> [len], len only with EIP-197 */
static int eth_cmd_speed(struct cmd_tbl *cmdtp, int flag,
			 int argc, char *const argv[])
{
#if ETH_CLI_EIP
	ulong port, seconds, len = EIP197_SPEED_PKT_LEN;

	if (argc != 3 && argc != 4)
		return CMD_RET_USAGE;
#else
	ulong port, seconds, len = 0;

	if (argc != 3)
		return CMD_RET_USAGE;
#endif
	if (eth_parse_ulong(argv[1], 0, ETH_CLI_SGMII_PORTS - 1, &port))
		return CMD_RET_USAGE;
	if (eth_parse_ulong(argv[2], 1, 3600, &seconds))
		return CMD_RET_USAGE;
#if ETH_CLI_EIP
	if (argc == 4) {
		if (!ax_hcp_get_eip()) {
			printf("[len] is only used with 'ax_eth eip on'\n");
			return CMD_RET_FAILURE;
		}
		if (eth_parse_ulong(argv[3], EIP197_SPEED_PKT_MIN,
				    EIP197_SPEED_PKT_MAX, &len)) {
			printf("len must be %d..%d\n", EIP197_SPEED_PKT_MIN,
			       EIP197_SPEED_PKT_MAX);
			return CMD_RET_FAILURE;
		}
	}
#endif

	return eth_sgmii_speed(port + 1, seconds, len);
}

#if ETH_CLI_P2P
/* ax_eth sgmii p2p <src port> <dst port|all> [count] */
static int eth_cmd_p2p(struct cmd_tbl *cmdtp, int flag,
		       int argc, char *const argv[])
{
	struct udiag_log log[ETH_CLI_SGMII_PORTS];
	ulong src, dst, count = 4;
	int total = 0;

	if (argc != 3 && argc != 4)
		return CMD_RET_USAGE;
	if (eth_parse_ulong(argv[1], 0, ETH_CLI_SGMII_PORTS - 1, &src))
		return CMD_RET_USAGE;
	if (argc == 4 && eth_parse_ulong(argv[3], 1, ULONG_MAX, &count))
		return CMD_RET_USAGE;

	if (strcmp(argv[2], "all")) {
		if (eth_parse_ulong(argv[2], 0, ETH_CLI_SGMII_PORTS - 1, &dst) ||
		    dst == src)
			return CMD_RET_USAGE;
		return eth_sgmii_p2p(src + 1, dst + 1, count);
	}

	for (dst = 0; dst < ETH_CLI_SGMII_PORTS; dst++) {
		if (dst == src)
			continue;
		log[total].result = eth_sgmii_p2p(src + 1, dst + 1, count);
		snprintf(log[total].test_name, sizeof(log[total].test_name),
			 "SGMII_%lu -> SGMII_%lu ping test", src, dst);
		total++;
		mdelay(1000);
	}

	return eth_print_summary("ETH SGMII P2P", log, total);
}
#endif

/*
 * ax_eth sgmii <test|monitor> <port|all>
 * ax_eth sgmii ping|recv|speed ...
 */
static int eth_cmd_sgmii(struct cmd_tbl *cmdtp, int flag,
			 int argc, char *const argv[])
{
	const struct eth_cli_test *testcase;

	if (!strcmp(argv[1], "ping"))
		return eth_cmd_ping(cmdtp, flag, argc - 1, &argv[1]);

	if (!strcmp(argv[1], "recv"))
		return eth_cmd_recv(cmdtp, flag, argc - 1, &argv[1]);

	if (!strcmp(argv[1], "speed"))
		return eth_cmd_speed(cmdtp, flag, argc - 1, &argv[1]);

#if ETH_CLI_P2P
	if (!strcmp(argv[1], "p2p"))
		return eth_cmd_p2p(cmdtp, flag, argc - 1, &argv[1]);
#endif

	testcase = eth_find_test(eth_sgmii_tests, ARRAY_SIZE(eth_sgmii_tests),
			  argv[1]);
	if (testcase)
		return eth_run_ports(testcase, argv[2], ETH_CLI_SGMII_PORTS,
				     "SGMII_%d Mac %s Loopback test",
				     "ETH SGMII %s Loopback");

	testcase = eth_find_test(eth_sgmii_monitors, ARRAY_SIZE(eth_sgmii_monitors),
			  argv[1]);
	if (testcase)
		return eth_run_ports(testcase, argv[2], ETH_CLI_SGMII_PORTS,
				     "SGMII_%d %s monitor",
				     "ETH SGMII %s Monitor");

	return CMD_RET_USAGE;
}

#if ETH_CLI_EIP
/* ax_eth eip [on|off] */
static int eth_cmd_eip(int argc, char *const argv[])
{
	if (argc == 3) {
		if (!strcmp(argv[2], "on"))
			ax_hcp_set_eip(true);
		else if (!strcmp(argv[2], "off"))
			ax_hcp_set_eip(false);
		else
			return CMD_RET_USAGE;
	} else if (argc != 2) {
		return CMD_RET_USAGE;
	}
	printf("EIP197 path: %s\n", ax_hcp_get_eip() ? "on" : "off");
	return CMD_RET_SUCCESS;
}
#endif

/* ax_eth <sgmii|rmii|xgmii> ..., ax_eth eip [on|off] */
static int do_ax_eth(struct cmd_tbl *cmdtp, int flag,
		     int argc, char *const argv[])
{
#if ETH_CLI_EIP
	if (argc >= 2 && !strcmp(argv[1], "eip"))
		return eth_cmd_eip(argc, argv);
#endif

	if (argc < 4)
		return CMD_RET_USAGE;

	if (!strcmp(argv[1], "rmii"))
		return eth_cmd_rmii(cmdtp, flag, argc - 1, &argv[1]);

	if (!strcmp(argv[1], "sgmii"))
		return eth_cmd_sgmii(cmdtp, flag, argc - 1, &argv[1]);

	if (!strcmp(argv[1], "xgmii"))
		return eth_cmd_xgmii(cmdtp, flag, argc - 1, &argv[1]);

	return CMD_RET_USAGE;
}

U_BOOT_CMD(
	ax_eth,
	6,
	1,
	do_ax_eth,
	"Axiado ETH diagnostic command",
	"sgmii internal <port|all>\n"
	"    - MAC internal (near-end) loopback test\n"
	"Test cases:\n"
	"ax_eth sgmii external <port|all>\n"
	"    - External PHY loopback test (auto-detect Realtek/Marvell PHY)\n"
	"ax_eth sgmii rj45 <port|all>\n"
	"    - RJ45 loopback test (requires RJ45 loopback plug)\n"
	"ax_eth rmii external <0|1|all>\n"
	"    - RMII external PHY MII loopback test (RMII0 = MAC-1, RMII1 = MAC-2)\n"
	"ax_eth xgmii internal 0\n"
	"    - XGMII (10G) RXAUI SerDes near-end loopback test\n"
	"ax_eth xgmii external 0\n"
	"    - XGMII (10G) external PHY PCS loopback test (Clause 45)\n"
#if ETH_CLI_EIP
	"ax_eth eip [on|off]\n"
	"    - Show or set the EIP-197 path for the loopback tests above:\n"
	"      on = traffic is encrypted/decrypted by EIP-197 (3-DES CBC),\n"
	"      off = bypass EIP, host FIFO (default)\n"
#endif
	"ax_eth sgmii ping <port|all> <ip> [count]\n"
	"    - ARP + ICMP echo to <ip> (default 4 times), no U-Boot net stack;\n"
	"      <ip> outside the subnet goes through the gateway\n"
	"ax_eth sgmii recv <port>\n"
	"    - Answer ARP/ping from the network until Ctrl+C\n"
#if ETH_CLI_EIP
	"ax_eth sgmii speed <port> <seconds> [len]\n"
#else
	"ax_eth sgmii speed <port> <seconds>\n"
#endif
	"    - Send raw broadcast frames for <seconds> and print the TX\n"
	"      speed (bytes * 8 / time), needs a link partner on the port;\n"
#if ETH_CLI_EIP
	"      with 'ax_eth eip on': <len>-byte IPv6/UDP packets (62..9572,\n"
	"      default 1200) encrypted by EIP-197, rate in pkts/s\n"
#endif
	"    (ping/recv: MAC/IP/gateway are per port, set in eth_net.h\n"
	"     as eth_net_port0_cfg..eth_net_port3_cfg)\n"
	"Monitors:\n"
	"ax_eth sgmii autoneg <port|all>\n"
	"    - Auto-Negotiation monitor\n"
	"ax_eth sgmii ge <port|all>\n"
	"    - GE monitor\n"
	"ax_eth sgmii broadcast <port|all>\n"
	"    - Broadcast frame monitor\n"
	"ax_eth sgmii crcfwd <port|all>\n"
	"    - CRC forwarding monitor\n"
	"ax_eth sgmii ctrlframe <port|all>\n"
	"    - Controller frame monitor\n"
	"ax_eth sgmii dropevents <port|all>\n"
	"    - Drop events monitor\n"
	"ax_eth sgmii fragments <port|all>\n"
	"    - Fragments packets monitor\n"
	"ax_eth sgmii hpi <port|all>\n"
	"    - HPI monitor\n"
);

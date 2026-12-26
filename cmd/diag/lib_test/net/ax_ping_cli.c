// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * ax_ping <port> <host> [-c count] [-i interval] [-s size] [-W timeout]
 * ICMP echo through lwIP on an HCP port started with an IP, Linux ping output.
 */
#include <command.h>
#include <console.h>
#include <stdio.h>
#include <time.h>
#include <vsprintf.h>
#include <linux/delay.h>

#include "lwip/raw.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"
#include "lwip/ip4_addr.h"
#include "lwip/inet_chksum.h"
#include "lwip/prot/icmp.h"
#include "lwip/prot/ip4.h"

#include "ax_lwip.h"

#define PING_DEF_SIZE		56
#define PING_MAX_SIZE		1400	/* one frame: no IP fragmentation in this port */
#define PING_DEF_INTERVAL_MS	1000
#define PING_DEF_TIMEOUT_MS	1000
#define PING_POLL_MS		2
#define PING_ID			0x4158

struct ping_ctx {
	u16_t seq;		/* outstanding request */
	bool got;
	u8_t ttl;
	u16_t icmp_len;
	ulong t_send_us;
	ulong rtt_us;
	ip4_addr_t dst;
};

static u8_t ping_recv(void *arg, struct raw_pcb *pcb, struct pbuf *p,
		      const ip_addr_t *addr)
{
	struct ping_ctx *c = arg;
	struct ip_hdr iph;
	struct icmp_echo_hdr e;
	u16_t hlen;

	if (p->tot_len < sizeof(iph) ||
	    pbuf_copy_partial(p, &iph, sizeof(iph), 0) != sizeof(iph))
		return 0;
	hlen = IPH_HL_BYTES(&iph);
	if (p->tot_len < hlen + sizeof(e) ||
	    pbuf_copy_partial(p, &e, sizeof(e), hlen) != sizeof(e))
		return 0;

	if (ICMPH_TYPE(&e) != ICMP_ER || e.id != lwip_htons(PING_ID) ||
	    e.seqno != lwip_htons(c->seq) || !ip4_addr_eq(ip_2_ip4(addr), &c->dst))
		return 0;

	if (!c->got) {
		c->got = true;
		c->ttl = IPH_TTL(&iph);
		c->icmp_len = p->tot_len - hlen;
		c->rtt_us = timer_get_us() - c->t_send_us;
	}
	pbuf_free(p);
	return 1;
}

static int ping_send(struct raw_pcb *pcb, struct ping_ctx *c, u16_t size)
{
	struct pbuf *p = pbuf_alloc(PBUF_IP, sizeof(struct icmp_echo_hdr) + size,
				    PBUF_RAM);
	struct icmp_echo_hdr *e;
	u8_t *data;
	u16_t i;
	err_t err;

	if (!p)
		return -ENOMEM;
	e = p->payload;
	ICMPH_TYPE_SET(e, ICMP_ECHO);
	ICMPH_CODE_SET(e, 0);
	e->chksum = 0;
	e->id = lwip_htons(PING_ID);
	e->seqno = lwip_htons(c->seq);
	data = (u8_t *)(e + 1);
	for (i = 0; i < size; i++)
		data[i] = 0x08 + i;	/* same pattern as Linux ping */
	e->chksum = inet_chksum(e, p->len);

	c->got = false;
	c->t_send_us = timer_get_us();
	err = raw_sendto(pcb, p, &c->dst);
	pbuf_free(p);
	return err == ERR_OK ? 0 : -EIO;
}

/* "0.2" -> 200: seconds with up to 3 decimals to ms */
static ulong ping_parse_ms(const char *s)
{
	ulong ms = simple_strtoul(s, (char **)&s, 10) * 1000;
	ulong scale = 100;

	if (*s == '.')
		for (s++; *s >= '0' && *s <= '9' && scale; s++, scale /= 10)
			ms += (*s - '0') * scale;
	return ms;
}

static ulong ping_isqrt(u64 v)
{
	u64 x = v, y;

	if (!v)
		return 0;
	for (y = (x + 1) / 2; y < x; y = (x + v / x) / 2)
		x = y;
	return x;
}

static int do_ax_ping(struct cmd_tbl *cmdtp, int flag, int argc,
		      char *const argv[])
{
	struct net_dev *dev;
	struct netif *nif;
	struct raw_pcb *pcb;
	struct ping_ctx c = { };
	ulong count = 0, interval_ms = PING_DEF_INTERVAL_MS;
	ulong timeout_ms = PING_DEF_TIMEOUT_MS, size = PING_DEF_SIZE;
	const char *host = NULL;
	ulong tx = 0, rx = 0, t_start, wait_ms, rtt_min = ~0UL, rtt_max = 0;
	u64 sum = 0, sumsq = 0;
	char dst_str[16];
	bool stop = false;
	int i;

	if (argc < 3)
		return CMD_RET_USAGE;
	dev = ax_lwip_dev_get(argv[1]);
	if (!dev)
		return CMD_RET_FAILURE;

	for (i = 2; i < argc; i++) {
		if (argv[i][0] != '-') {
			host = argv[i];
		} else if (!strcmp(argv[i], "-d")) {
			ax_lwip_debug(true);
		} else if (i + 1 < argc && !strcmp(argv[i], "-c")) {
			count = simple_strtoul(argv[++i], NULL, 0);
		} else if (i + 1 < argc && !strcmp(argv[i], "-i")) {
			interval_ms = ping_parse_ms(argv[++i]);
		} else if (i + 1 < argc && !strcmp(argv[i], "-s")) {
			size = simple_strtoul(argv[++i], NULL, 0);
		} else if (i + 1 < argc && !strcmp(argv[i], "-W")) {
			timeout_ms = ping_parse_ms(argv[++i]);
		} else {
			return CMD_RET_USAGE;
		}
	}
	if (!host || size > PING_MAX_SIZE || !interval_ms || !timeout_ms)
		return CMD_RET_USAGE;
	if (!ip4addr_aton(host, &c.dst)) {
		printf("ping: %s: only dotted IPv4 addresses (no DNS)\n", host);
		return CMD_RET_FAILURE;
	}

	nif = ax_lwip_netif(dev);
	if (!nif) {
		printf("port %u has no IP: ax_net start %u <speed> <ip>\n",
		       ax_lwip_dev_port(dev), ax_lwip_dev_port(dev));
		return CMD_RET_FAILURE;
	}

	pcb = raw_new(IP_PROTO_ICMP);
	if (!pcb)
		return CMD_RET_FAILURE;
	raw_bind_netif(pcb, nif);
	raw_recv(pcb, ping_recv, &c);

	strlcpy(dst_str, ip4addr_ntoa(&c.dst), sizeof(dst_str));
	printf("PING %s (%s) %lu(%lu) bytes of data.\n", dst_str, dst_str, size,
	       size + 28);

	t_start = get_timer(0);
	while (!stop && (!count || tx < count)) {
		ulong t0;

		c.seq = tx + 1;
		if (ping_send(pcb, &c, size))
			break;
		tx++;

		/* last request: wait the full timeout, else until the next send */
		wait_ms = (count && tx == count) ? timeout_ms : interval_ms;
		t0 = get_timer(0);
		while (!stop && get_timer(t0) < wait_ms) {
			ax_lwip_poll(dev, PING_POLL_MS);
			stop = ctrlc();
			if (c.got && count && tx == count)
				break;
		}

		if (c.got) {
			ulong us = c.rtt_us;

			printf("%u bytes from %s: icmp_seq=%u ttl=%u time=%lu.%03lu ms\n",
			       c.icmp_len, dst_str, c.seq, c.ttl, us / 1000,
			       us % 1000);
			rx++;
			sum += us;
			sumsq += (u64)us * us;
			rtt_min = min(rtt_min, us);
			rtt_max = max(rtt_max, us);
		}
	}
	raw_remove(pcb);

	ax_lwip_debug(false);
	printf("\n--- %s ping statistics ---\n", dst_str);
	printf("%lu packets transmitted, %lu received, %lu%% packet loss, time %lums\n",
	       tx, rx, tx ? (tx - rx) * 100 / tx : 0, get_timer(t_start));
	if (rx) {
		u64 avg = sum / rx;
		u64 var = sumsq / rx - avg * avg;

		printf("rtt min/avg/max/mdev = %lu.%03lu/%llu.%03llu/%lu.%03lu/%lu.%03lu ms\n",
		       rtt_min / 1000, rtt_min % 1000, avg / 1000, avg % 1000,
		       rtt_max / 1000, rtt_max % 1000, ping_isqrt(var) / 1000,
		       ping_isqrt(var) % 1000);
	}

	return rx ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

U_BOOT_CMD(ax_ping, 10, 0, do_ax_ping, "ICMP echo through an HCP port (lwIP)",
	"<port> <host> [-c count] [-i interval_s] [-s size] [-W timeout_s] [-d]\n"
	"    - ping a dotted IPv4 host from a port started with an IP\n"
	"      (ax_net start <port> <speed> <ip>); runs until Ctrl+C without -c");

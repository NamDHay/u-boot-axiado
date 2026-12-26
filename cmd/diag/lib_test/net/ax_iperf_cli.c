// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * ax_iperf <port> -c <server> [-p port] [-t sec] [-i sec] [-R]
 * iperf3 TCP client (control + one data stream) over lwIP, iperf3 output.
 * Protocol: iperf3 src/iperf_api.c (cookie, state bytes, length-prefixed JSON).
 */
#include <command.h>
#include <console.h>
#include <stdio.h>
#include <time.h>
#include <vsprintf.h>
#include <linux/delay.h>

#include "lwip/tcp.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"
#include "lwip/ip4_addr.h"

#include "ax_lwip.h"

#define IPERF_DEF_PORT		5201
#define IPERF_DEF_TIME_S	10
#define IPERF_DEF_INTERVAL_S	1
#define IPERF_COOKIE_SIZE	37	/* 36 chars + NUL */
#define IPERF_STREAM_ID		5	/* shown as [  5] */
#define IPERF_BLOCK		8192	/* pattern buffer, written without copy */
#define IPERF_PARAM_LEN		131072	/* "len" sent to the server */
#define IPERF_CTL_BUF		4096
#define IPERF_POLL_MS		2
#define IPERF_CONNECT_TIMEOUT_MS	5000
#define IPERF_STATE_TIMEOUT_MS	10000
#define IPERF_DRAIN_TIMEOUT_MS	3000

/* iperf3 states (signed char on the wire) */
#define TEST_START		1
#define TEST_RUNNING		2
#define TEST_END		4
#define PARAM_EXCHANGE		9
#define CREATE_STREAMS		10
#define SERVER_TERMINATE	11
#define CLIENT_TERMINATE	12
#define EXCHANGE_RESULTS	13
#define DISPLAY_RESULTS		14
#define IPERF_DONE		16
#define ACCESS_DENIED		(-1)

struct ip_conn {
	struct tcp_pcb *pcb;
	bool connected;
	bool closed;		/* peer closed or error */
	err_t err;
	u64 bytes;		/* data stream: bytes received */
	u8 rx[IPERF_CTL_BUF];	/* control stream: received bytes, not yet consumed */
	int rx_len;
	bool is_ctl;
};

static u8 iperf_pattern[IPERF_BLOCK];
/* static: no heap use, no allocation failure to report (one test at a time) */
static struct ip_conn iperf_conns[2];
static char iperf_srv_json[IPERF_CTL_BUF];

static err_t conn_connected(void *arg, struct tcp_pcb *pcb, err_t err)
{
	struct ip_conn *c = arg;

	c->connected = true;
	c->err = err;
	return ERR_OK;
}

static void conn_err(void *arg, err_t err)
{
	struct ip_conn *c = arg;

	c->pcb = NULL;		/* lwIP already freed it */
	c->closed = true;
	c->err = err;
}

static err_t conn_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err)
{
	struct ip_conn *c = arg;
	u16_t n;

	if (!p) {
		c->closed = true;
		return ERR_OK;
	}
	if (!c->is_ctl) {
		c->bytes += p->tot_len;
		tcp_recved(pcb, p->tot_len);
		pbuf_free(p);
		return ERR_OK;
	}

	/* control: keep what fits and give the window back only for that */
	n = min_t(u16_t, p->tot_len, sizeof(c->rx) - c->rx_len);
	pbuf_copy_partial(p, c->rx + c->rx_len, n, 0);
	c->rx_len += n;
	tcp_recved(pcb, n);
	if (n < p->tot_len)
		return ERR_MEM;	/* lwIP keeps p and calls us again later */
	pbuf_free(p);
	return ERR_OK;
}

static void conn_close(struct ip_conn *c)
{
	if (!c->pcb)
		return;
	tcp_arg(c->pcb, NULL);
	tcp_recv(c->pcb, NULL);
	tcp_err(c->pcb, NULL);
	if (tcp_close(c->pcb) != ERR_OK)
		tcp_abort(c->pcb);
	c->pcb = NULL;
}

static const char *conn_strerr(err_t err)
{
	switch (err) {
	case ERR_RST: case ERR_ABRT: return "Connection refused";
	case ERR_TIMEOUT: return "Connection timed out";
	default: return "Connection error";
	}
}

/* connect and wait; 0 or -errno (message printed) */
static int conn_open(struct net_dev *dev, struct netif *nif, struct ip_conn *c,
		     const ip4_addr_t *dst, u16_t port, bool is_ctl)
{
	ulong t0 = get_timer(0);
	err_t err;

	memset(c, 0, sizeof(*c));
	c->is_ctl = is_ctl;
	c->pcb = tcp_new();
	if (!c->pcb) {
		printf("iperf3: error - tcp_new failed (out of memory)\n");
		return -ENOMEM;
	}
	tcp_bind_netif(c->pcb, nif);
	tcp_arg(c->pcb, c);
	tcp_recv(c->pcb, conn_recv);
	tcp_err(c->pcb, conn_err);
	err = tcp_connect(c->pcb, dst, port, conn_connected);
	if (err != ERR_OK) {
		printf("iperf3: error - tcp_connect to %s:%u failed (lwIP err %d: %s)\n",
		       ip4addr_ntoa(dst), port, err,
		       err == ERR_RTE ? "no route, set a gateway in ax_net start" : "see lwip/err.h");
		return -EIO;
	}
	printf("%s stream: SYN sent from port %u\n", is_ctl ? "control" : "data",
	       c->pcb->local_port);

	while (!c->connected && !c->closed) {
		ax_lwip_poll(dev, IPERF_POLL_MS);
		if (ctrlc())
			return -EINTR;
		if (get_timer(t0) > IPERF_CONNECT_TIMEOUT_MS) {
			printf("iperf3: error - unable to connect to server: Connection timed out (no ARP reply or SYN-ACK)\n");
			return -ECONNREFUSED;
		}
	}
	if (c->err != ERR_OK || c->closed) {
		printf("iperf3: error - unable to connect to server: %s\n",
		       conn_strerr(c->err));
		return -ECONNREFUSED;
	}
	return 0;
}

static int conn_write(struct net_dev *dev, struct ip_conn *c, const void *buf,
		      int len)
{
	ulong t0 = get_timer(0);

	while (len > 0) {
		u16_t n;

		if (!c->pcb || c->closed)
			return -ECONNRESET;
		n = min_t(int, len, tcp_sndbuf(c->pcb));
		if (n && tcp_write(c->pcb, buf, n, TCP_WRITE_FLAG_COPY) == ERR_OK) {
			buf += n;
			len -= n;
			t0 = get_timer(0);
		}
		tcp_output(c->pcb);
		ax_lwip_poll(dev, IPERF_POLL_MS);
		if (ctrlc())
			return -EINTR;
		if (get_timer(t0) > IPERF_STATE_TIMEOUT_MS)
			return -ETIMEDOUT;
	}
	return 0;
}

/* control stream: exactly len bytes, or -errno */
static int ctl_read(struct net_dev *dev, struct ip_conn *c, void *buf, int len)
{
	ulong t0 = get_timer(0);

	while (c->rx_len < len) {
		if (c->closed)
			return -ECONNRESET;
		ax_lwip_poll(dev, IPERF_POLL_MS);
		if (ctrlc())
			return -EINTR;
		if (get_timer(t0) > IPERF_STATE_TIMEOUT_MS)
			return -ETIMEDOUT;
	}
	memcpy(buf, c->rx, len);
	c->rx_len -= len;
	memmove(c->rx, c->rx + len, c->rx_len);
	return 0;
}

static int ctl_state(struct net_dev *dev, struct ip_conn *c, int want)
{
	s8 st;
	int ret = ctl_read(dev, c, &st, 1);

	if (ret)
		return ret;
	if (st != want) {
		if (st == ACCESS_DENIED)
			printf("iperf3: error - the server is busy running a test. try again later\n");
		else
			printf("iperf3: error - unexpected state %d (want %d)\n", st, want);
		return -EPROTO;
	}
	return 0;
}

static int ctl_send_state(struct net_dev *dev, struct ip_conn *c, s8 st)
{
	return conn_write(dev, c, &st, 1);
}

/* length-prefixed (big endian) JSON */
static int ctl_send_json(struct net_dev *dev, struct ip_conn *c, const char *json)
{
	u32_t len = lwip_htonl(strlen(json));
	int ret = conn_write(dev, c, &len, 4);

	return ret ? ret : conn_write(dev, c, json, strlen(json));
}

/* returns the JSON in buf (NUL terminated); the rest of an oversize one is dropped */
static int ctl_recv_json(struct net_dev *dev, struct ip_conn *c, char *buf, int size)
{
	u32_t be;
	u32 len;
	int ret = ctl_read(dev, c, &be, 4);

	if (ret)
		return ret;
	len = lwip_ntohl(be);
	if (len >= size)
		return -EMSGSIZE;
	ret = ctl_read(dev, c, buf, len);
	buf[ret ? 0 : len] = 0;
	return ret;
}

/* ---- iperf3 style number formatting, integers only ---- */

/* three significant digits: 9.41 / 94.1 / 941 */
static void fmt3(char *out, int size, u64 x100)
{
	if (x100 < 1000)
		snprintf(out, size, "%u.%02u", (uint)(x100 / 100), (uint)(x100 % 100));
	else if (x100 < 10000)
		snprintf(out, size, "%u.%u", (uint)(x100 / 100), (uint)(x100 % 100 / 10));
	else
		snprintf(out, size, "%u", (uint)(x100 / 100));
}

static void fmt_bytes(char *out, int size, u64 b)
{
	char num[16];
	const char *unit = "Bytes";
	u64 div = 1;

	if (b >= 1ULL << 30) { unit = "GBytes"; div = 1ULL << 30; }
	else if (b >= 1ULL << 20) { unit = "MBytes"; div = 1ULL << 20; }
	else if (b >= 1ULL << 10) { unit = "KBytes"; div = 1ULL << 10; }
	fmt3(num, sizeof(num), b * 100 / div);
	snprintf(out, size, "%s %s", num, unit);
}

static void fmt_rate(char *out, int size, u64 bytes, ulong ms)
{
	u64 bits = ms ? bytes * 8 * 1000 / ms : 0;
	char num[16];
	const char *unit = "bits/sec";
	u64 div = 1;

	if (bits >= 1000000000ULL) { unit = "Gbits/sec"; div = 1000000000ULL; }
	else if (bits >= 1000000) { unit = "Mbits/sec"; div = 1000000; }
	else if (bits >= 1000) { unit = "Kbits/sec"; div = 1000; }
	fmt3(num, sizeof(num), bits * 100 / div);
	snprintf(out, size, "%s %s", num, unit);
}

static void fmt_time(char *out, int size, ulong ms)
{
	snprintf(out, size, "%lu.%02lu", ms / 1000, ms % 1000 / 10);
}

static void print_line(ulong t0_ms, ulong t1_ms, u64 bytes, const char *tag)
{
	char a[12], b[12], by[24], rate[24];

	fmt_time(a, sizeof(a), t0_ms);
	fmt_time(b, sizeof(b), t1_ms);
	fmt_bytes(by, sizeof(by), bytes);
	fmt_rate(rate, sizeof(rate), bytes, t1_ms - t0_ms);
	printf("[%3d] %5s-%-5s  sec  %-13s %-15s %s\n", IPERF_STREAM_ID, a, b,
	       by, rate, tag);
}

/* "bytes": N inside the server results JSON */
static u64 json_bytes(const char *json)
{
	const char *p = strstr(json, "\"bytes\":");

	return p ? simple_strtoull(p + 8, NULL, 10) : 0;
}

static void make_cookie(char *c)
{
	static const char abc[] = "abcdefghijklmnopqrstuvwxyz234567";
	u32 x = (u32)timer_get_us() | 1;
	int i;

	for (i = 0; i < IPERF_COOKIE_SIZE - 1; i++) {
		x ^= x << 13; x ^= x >> 17; x ^= x << 5;
		c[i] = abc[x & 31];
	}
	c[i] = 0;
}

static int iperf_client(struct net_dev *dev, struct netif *nif,
			const ip4_addr_t *srv, u16_t port, ulong secs,
			ulong interval_s, bool reverse)
{
	struct ip_conn *ctl, *data;
	char cookie[IPERF_COOKIE_SIZE], json[512], *srv_json;
	ulong t_start, next_rep, last_t = 0, elapsed, t_ctrlc = 0;
	u64 sent = 0, last_bytes = 0, srv_bytes = 0;
	int ret;

	ctl = &iperf_conns[0];
	data = &iperf_conns[1];
	srv_json = iperf_srv_json;
	memset(iperf_conns, 0, sizeof(iperf_conns));

	printf("Connecting to host %s, port %u\n", ip4addr_ntoa(srv), port);
	ret = conn_open(dev, nif, ctl, srv, port, true);
	if (ret)
		goto out;

	make_cookie(cookie);
	ret = conn_write(dev, ctl, cookie, sizeof(cookie));
	if (!ret)
		ret = ctl_state(dev, ctl, PARAM_EXCHANGE);
	if (ret)
		goto out;

	snprintf(json, sizeof(json),
		 "{\"tcp\":true,\"omit\":0,\"time\":%lu,\"parallel\":1,"
		 "\"len\":%d,\"pacing_timer\":1000,%s\"client_version\":\"3.9\"}",
		 secs, IPERF_PARAM_LEN, reverse ? "\"reverse\":true," : "");
	ret = ctl_send_json(dev, ctl, json);
	if (!ret)
		ret = ctl_state(dev, ctl, CREATE_STREAMS);
	if (ret)
		goto out;

	ret = conn_open(dev, nif, data, srv, port, false);
	if (!ret)
		ret = conn_write(dev, data, cookie, sizeof(cookie));
	if (!ret)
		ret = ctl_state(dev, ctl, TEST_START);
	if (!ret)
		ret = ctl_state(dev, ctl, TEST_RUNNING);
	if (ret)
		goto out;

	/* two calls: ip4addr_ntoa() returns one static buffer */
	printf("[%3d] local %s port %u ", IPERF_STREAM_ID,
	       ip4addr_ntoa(netif_ip4_addr(nif)), data->pcb->local_port);
	printf("connected to %s port %u\n", ip4addr_ntoa(srv), port);
	printf("[ ID] Interval           Transfer     Bitrate\n");

	t_start = get_timer(0);
	next_rep = interval_s * 1000;
	while ((elapsed = get_timer(t_start)) < secs * 1000) {
		bool new_ms = elapsed != t_ctrlc;
		ulong wait = IPERF_POLL_MS;

		/* once per ms: ctrlc() reads the UART, too slow for every frame */
		t_ctrlc = elapsed;
		if (new_ms && ctrlc()) {
			ctl_send_state(dev, ctl, CLIENT_TERMINATE);
			printf("iperf3: interrupt - the client has terminated\n");
			ret = -EINTR;
			goto out;
		}
		if (data->closed) {
			printf("iperf3: error - control socket has closed unexpectedly\n");
			ret = -ECONNRESET;
			goto out;
		}

		if (!reverse) {
			u16_t avail;

			/* the pattern is constant: lwIP references it, no copy */
			while ((avail = tcp_sndbuf(data->pcb)) >= TCP_MSS) {
				u16_t n = min_t(u16_t, avail, IPERF_BLOCK);

				if (tcp_write(data->pcb, iperf_pattern, n, 0) != ERR_OK)
					break;
				sent += n;
			}
			tcp_output(data->pcb);
			if (tcp_sndbuf(data->pcb) >= TCP_MSS)
				wait = 0;
		}
		ax_lwip_poll(dev, wait);

		elapsed = get_timer(t_start);
		if (elapsed >= next_rep && next_rep <= secs * 1000) {
			u64 now = reverse ? data->bytes : sent;

			print_line(last_t, elapsed, now - last_bytes, "");
			last_t = elapsed;
			last_bytes = now;
			next_rep += interval_s * 1000;
		}
	}
	elapsed = get_timer(t_start);
	if (elapsed > last_t + 10)
		print_line(last_t, elapsed, (reverse ? data->bytes : sent) - last_bytes, "");

	/* sender: let the queue drain so the server counts what we report */
	if (!reverse) {
		ulong t0 = get_timer(0);

		while (tcp_sndbuf(data->pcb) < TCP_SND_BUF &&
		       get_timer(t0) < IPERF_DRAIN_TIMEOUT_MS && !data->closed)
			ax_lwip_poll(dev, IPERF_POLL_MS);
	}

	ret = ctl_send_state(dev, ctl, TEST_END);
	if (!ret)
		ret = ctl_state(dev, ctl, EXCHANGE_RESULTS);
	if (ret)
		goto out;

	snprintf(json, sizeof(json),
		 "{\"cpu_util_total\":0,\"cpu_util_user\":0,\"cpu_util_system\":0,"
		 "\"sender_has_retransmits\":0,\"streams\":[{\"id\":1,\"bytes\":%llu,"
		 "\"retransmits\":-1,\"jitter\":0,\"errors\":0,\"omitted_errors\":0,"
		 "\"packets\":0,\"omitted_packets\":0,\"start_time\":0,\"end_time\":%lu.%06lu}]}",
		 (unsigned long long)(reverse ? data->bytes : sent),
		 elapsed / 1000, elapsed % 1000 * 1000);
	ret = ctl_send_json(dev, ctl, json);
	if (!ret)
		ret = ctl_recv_json(dev, ctl, srv_json, IPERF_CTL_BUF);
	if (!ret)
		ret = ctl_state(dev, ctl, DISPLAY_RESULTS);
	if (ret)
		goto out;
	srv_bytes = json_bytes(srv_json);

	printf("- - - - - - - - - - - - - - - - - - - - - - - - -\n");
	printf("[ ID] Interval           Transfer     Bitrate\n");
	print_line(0, elapsed, reverse ? srv_bytes : sent, "sender");
	print_line(0, elapsed, reverse ? data->bytes : srv_bytes, "receiver");
	ctl_send_state(dev, ctl, IPERF_DONE);
	printf("\niperf Done.\n");
out:
	if (ret && ret != -EINTR && ret != -ECONNREFUSED && ret != -EPROTO)
		printf("iperf3: error - %s (%d)\n",
		       ret == -ETIMEDOUT ? "timed out" : "test failed", ret);
	conn_close(data);
	conn_close(ctl);
	ax_lwip_poll(dev, IPERF_POLL_MS);
	return ret;
}

static int do_ax_iperf(struct cmd_tbl *cmdtp, int flag, int argc,
		       char *const argv[])
{
	struct net_dev *dev;
	struct netif *nif;
	ip4_addr_t srv;
	const char *host = NULL;
	ulong port = IPERF_DEF_PORT, secs = IPERF_DEF_TIME_S;
	ulong interval = IPERF_DEF_INTERVAL_S;
	bool reverse = false;
	int i, ret;

	if (argc < 4)
		return CMD_RET_USAGE;
	dev = ax_lwip_dev_get(argv[1]);
	if (!dev)
		return CMD_RET_FAILURE;

	for (i = 2; i < argc; i++) {
		if (!strcmp(argv[i], "-R")) {
			reverse = true;
		} else if (!strcmp(argv[i], "-d")) {
			ax_lwip_debug(true);
		} else if (!strcmp(argv[i], "-s") || !strcmp(argv[i], "-u")) {
			printf("iperf3: only the TCP client (-c) is supported\n");
			return CMD_RET_FAILURE;
		} else if (i + 1 < argc && !strcmp(argv[i], "-c")) {
			host = argv[++i];
		} else if (i + 1 < argc && !strcmp(argv[i], "-p")) {
			port = simple_strtoul(argv[++i], NULL, 0);
		} else if (i + 1 < argc && !strcmp(argv[i], "-t")) {
			secs = simple_strtoul(argv[++i], NULL, 0);
		} else if (i + 1 < argc && !strcmp(argv[i], "-i")) {
			interval = simple_strtoul(argv[++i], NULL, 0);
		} else {
			return CMD_RET_USAGE;
		}
	}
	if (!host || !port || port > 65535 || !secs || !interval)
		return CMD_RET_USAGE;
	if (!ip4addr_aton(host, &srv)) {
		printf("iperf3: error - %s: only dotted IPv4 addresses (no DNS)\n", host);
		return CMD_RET_FAILURE;
	}

	nif = ax_lwip_netif(dev);
	if (!nif) {
		printf("port %u has no IP: ax_net start %u <speed> <ip>\n",
		       ax_lwip_dev_port(dev), ax_lwip_dev_port(dev));
		return CMD_RET_FAILURE;
	}

	ret = iperf_client(dev, nif, &srv, port, secs, interval, reverse);
	ax_lwip_debug(false);
	return ret ? CMD_RET_FAILURE : CMD_RET_SUCCESS;
}

U_BOOT_CMD(ax_iperf, 12, 0, do_ax_iperf, "iperf3 TCP client through an HCP port (lwIP)",
	"<port> -c <server> [-p port] [-t sec] [-i sec] [-R] [-d]\n"
	"    - iperf3 client (TCP only) from a port started with an IP\n"
	"      (ax_net start <port> <speed> <ip>); -R: server sends (reverse),\n"
	"      default 10 s, 1 s reports, port 5201; -d: print every frame; Ctrl+C stops it");

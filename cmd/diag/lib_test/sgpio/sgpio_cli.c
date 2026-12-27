// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <command.h>
#include <dm.h>
#include <vsprintf.h>
#include <linux/errno.h>
#include <linux/types.h>

#include "ax_sgpio.h"

#define AX_SGPIO_MAX_BUS	2
#define AX_SGPIO_MAX_DATA_LEN	16	/* 32-bit words = 512 bits */
#define AX_SGPIO_LB_PATTERN	0xAABBCCDDU
#define AX_SGPIO_LB_SRC		0

/* Parse a bus number; returns -EINVAL if out of range. */
static int ax_sgpio_parse_bus(const char *arg)
{
	ulong bus = simple_strtoul(arg, NULL, 0);

	if (bus >= AX_SGPIO_MAX_BUS) {
		printf("Invalid bus %lu (0..%d)\n", bus, AX_SGPIO_MAX_BUS - 1);
		return -EINVAL;
	}

	return bus;
}

/* Parse a word count (1..AX_SGPIO_MAX_DATA_LEN); returns -EINVAL if out of range. */
static int ax_sgpio_parse_words(const char *arg)
{
	ulong words = simple_strtoul(arg, NULL, 0);

	if (!words || words > AX_SGPIO_MAX_DATA_LEN) {
		printf("Invalid word count %lu (1..%d)\n", words,
		       AX_SGPIO_MAX_DATA_LEN);
		return -EINVAL;
	}

	return words;
}

static int ax_sgpio_parse_data(int argc, char *const argv[],
			       u32 *buf, int max_len)
{
	int i;

	if (argc > max_len)
		return -ENOMEM;

	for (i = 0; i < argc; i++)
		buf[i] = hextoul(argv[i], NULL);

	return argc;
}

static void ax_sgpio_dump_data(const u32 *buf, int len)
{
	int i;

	for (i = 0; i < len; i++) {
		if ((i % 4) == 0)
			printf("%08x: ", i * 4);

		printf("%08x ", buf[i]);

		if ((i % 4) == 3 || i == len - 1)
			printf("\n");
	}
}

static int do_ax_sgpio_request(struct cmd_tbl *cmdtp, int flag,
			       int argc, char *const argv[])
{
	int bus;
	u16 ngpios;
	u32 speed = 0;
	int ret;

	if (argc != 3 && argc != 4)
		return CMD_RET_USAGE;

	bus = ax_sgpio_parse_bus(argv[1]);
	if (bus < 0)
		return CMD_RET_FAILURE;
	ngpios = simple_strtoul(argv[2], NULL, 0);
	if (argc == 4)
		speed = simple_strtoul(argv[3], NULL, 0);

	ret = ax_sgpio_request(bus, ngpios, speed);
	if (ret) {
		printf("SGPIO setup failed: %d\n", ret);
		return CMD_RET_FAILURE;
	}

	return CMD_RET_SUCCESS;
}

static int do_ax_sgpio_put(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	u32 tx_buf[AX_SGPIO_MAX_DATA_LEN];
	int bus;
	int len;
	int ret;

	if (argc < 3)
		return CMD_RET_USAGE;

	bus = ax_sgpio_parse_bus(argv[1]);
	if (bus < 0)
		return CMD_RET_FAILURE;

	len = ax_sgpio_parse_data(argc - 2, &argv[2], tx_buf,
				  AX_SGPIO_MAX_DATA_LEN);
	if (len < 0) {
		printf("Too many words (max %d)\n", AX_SGPIO_MAX_DATA_LEN);
		return CMD_RET_FAILURE;
	}

	ret = ax_sgpio_set_value(bus, tx_buf, len);
	if (ret) {
		printf("SGPIO put failed: %d\n", ret);
		return CMD_RET_FAILURE;
	}

	return CMD_RET_SUCCESS;
}

static int do_ax_sgpio_get(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	u32 rx_buf[AX_SGPIO_MAX_DATA_LEN] = { 0 };
	int bus;
	int len;
	int ret;

	if (argc != 3)
		return CMD_RET_USAGE;

	bus = ax_sgpio_parse_bus(argv[1]);
	if (bus < 0)
		return CMD_RET_FAILURE;

	len = ax_sgpio_parse_words(argv[2]);
	if (len < 0)
		return CMD_RET_FAILURE;

	ret = ax_sgpio_get_value(bus, rx_buf, len);
	if (ret) {
		printf("SGPIO get failed: %d\n", ret);
		return CMD_RET_FAILURE;
	}

	printf("SGPIO%d read (%d words):\n", bus, len);
	ax_sgpio_dump_data(rx_buf, len);

	return CMD_RET_SUCCESS;
}

static int do_ax_sgpio_ext_lb(struct cmd_tbl *cmdtp, int flag,
			      int argc, char *const argv[])
{
	u32 tx_buf[AX_SGPIO_MAX_DATA_LEN];
	u32 rx_buf[AX_SGPIO_MAX_DATA_LEN] = { 0 };
	int src = AX_SGPIO_LB_SRC;
	int dst;
	int len = AX_SGPIO_MAX_DATA_LEN;
	int ret;
	int i;

	/* ext_lb [src] [dst] [words] */
	if (argc > 4)
		return CMD_RET_USAGE;

	if (argc >= 2) {
		src = ax_sgpio_parse_bus(argv[1]);
		if (src < 0)
			return CMD_RET_FAILURE;
	}

	/* Default dst is the other bus */
	dst = src ? 0 : 1;

	if (argc >= 3) {
		dst = ax_sgpio_parse_bus(argv[2]);
		if (dst < 0)
			return CMD_RET_FAILURE;
	}

	if (src == dst) {
		printf("src and dst must be different buses\n");
		return CMD_RET_FAILURE;
	}

	if (argc == 4) {
		len = ax_sgpio_parse_words(argv[3]);
		if (len < 0)
			return CMD_RET_FAILURE;
	}

	for (i = 0; i < len; i++)
		tx_buf[i] = AX_SGPIO_LB_PATTERN;

	printf("SGPIO%d send pattern (%d words)\n", src, len);
	ret = ax_sgpio_set_value(src, tx_buf, len);
	if (ret) {
		printf("SGPIO put failed: %d\n", ret);
		return CMD_RET_FAILURE;
	}
	ax_sgpio_dump_data(tx_buf, len);

	printf("SGPIO%d receive pattern\n", dst);
	ret = ax_sgpio_get_value(dst, rx_buf, len);
	if (ret) {
		printf("SGPIO get failed: %d\n", ret);
		return CMD_RET_FAILURE;
	}
	ax_sgpio_dump_data(rx_buf, len);

	for (i = 0; i < len; i++) {
		if (tx_buf[i] != rx_buf[i]) {
			printf("Loopback test failed at word %d\n", i);
			printf("Write  : 0x%08x\n", tx_buf[i]);
			printf("Read   : 0x%08x\n", rx_buf[i]);
			return CMD_RET_FAILURE;
		}
	}

	printf("SGPIO External Loopback Test Passed\n");

	return CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_sgpio,
	"request <bus> <ngpios> [speed]\n"
	"    - Initialize SGPIO device (ngpios: multiple of 32, max 512)\n"
	"      speed: shift clock in Hz, default 3125000. It is rounded down to\n"
	"      100 MHz / n, n = 2..4096 (50 MHz .. 24.4 kHz)\n"
	"ax_sgpio put <bus> <word0> [word1 ...]\n"
	"    - Write 32-bit hex words to SGPIO device (max 16)\n"
	"ax_sgpio get <bus> <words>\n"
	"    - Read <words> 32-bit words from SGPIO device (1..16)\n"
	"ax_sgpio ext_lb [src] [dst] [words]\n"
	"    - External loopback SGPIO<src> -> SGPIO<dst>\n"
	"      (src != dst; default src 0, dst = other bus, 16 words)"
);

U_BOOT_CMD_WITH_SUBCMDS(ax_sgpio, "Axiado bare-metal SGPIO diagnostics test", ax_sgpio_help_text,
	U_BOOT_SUBCMD_MKENT(request, 4, 1, do_ax_sgpio_request),
	U_BOOT_SUBCMD_MKENT(put, CONFIG_SYS_MAXARGS, 1, do_ax_sgpio_put),
	U_BOOT_SUBCMD_MKENT(get, 3, 1, do_ax_sgpio_get),
	U_BOOT_SUBCMD_MKENT(ext_lb, 4, 1, do_ax_sgpio_ext_lb));

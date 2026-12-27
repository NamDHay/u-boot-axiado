// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * U-Boot "ax_saradc" command: SARADC diagnostics.
 */

#include <command.h>
#include <dm.h>
#include <errno.h>
#include <stdio.h>
#include <vsprintf.h>
#include <linux/bitops.h>
#include <linux/printk.h>

#include "ax_adc.h"
#include "ax_cmd_ret.h"

#define AX_SARADC_NUM_CHANNELS	16

static int ax_saradc_parse_uint(const char *str, int base, unsigned long *val)
{
	char *endp;

	if (!*str)
		return -EINVAL;

	*val = simple_strtoul(str, &endp, base);

	return *endp ? -EINVAL : 0;
}

/* Parse <total_channel> (1..16) and convert it to the mask of channels 0..n-1 */
static int ax_saradc_parse_total(const char *str, unsigned int *total,
			      unsigned int *mask)
{
	unsigned long n;

	if (ax_saradc_parse_uint(str, 10, &n))
		return -EINVAL;

	if (!n || n > AX_SARADC_NUM_CHANNELS)
		return -ERANGE;

	*total = n;
	*mask = GENMASK(n - 1, 0);

	return 0;
}

static int do_ax_adc_start(int argc, char *const argv[])
{
	unsigned int total, mask;
	int ret;

	if (argc != 3)
		return CMD_RET_USAGE;

	if (ax_saradc_parse_total(argv[2], &total, &mask)) {
		printf("Invalid total channel (1..%d): %s\n",
		       AX_SARADC_NUM_CHANNELS, argv[2]);
		return AX_ADC_ERR_CHANNEL;
	}

	ret = ax_saradc_start_channels(mask);
	if (ret) {
		printf("Start channels failed: %s (%d)\n", ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	printf("Started channels 0..%u\n", total - 1);

	return CMD_RET_SUCCESS;
}

static int do_ax_adc_single(int argc, char *const argv[])
{
	unsigned long channel, min, max;
	unsigned int data;
	int ret;

	/* <min> <max> are optional, but only as a pair */
	if (argc != 3 && argc != 5)
		return CMD_RET_USAGE;

	if (ax_saradc_parse_uint(argv[2], 10, &channel) ||
	    channel >= AX_SARADC_NUM_CHANNELS) {
		printf("Invalid channel (0..%d): %s\n",
		       AX_SARADC_NUM_CHANNELS - 1, argv[2]);
		return AX_ADC_ERR_CHANNEL;
	}

	/* min/max accept decimal or 0x-prefixed hex */
	if (argc == 5 &&
	    (ax_saradc_parse_uint(argv[3], 0, &min) ||
	     ax_saradc_parse_uint(argv[4], 0, &max) || min > max)) {
		printf("Invalid range: %s %s\n", argv[3], argv[4]);
		return AX_ADC_ERR_DATA_RANGE;
	}

	ret = ax_saradc_start_channel(channel);
	if (ret) {
		printf("Start channel %lu failed: %s (%d)\n", channel, ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	ret = ax_saradc_channel_data(channel, &data);
	if (ret) {
		printf("Read channel %lu failed: %s (%d)\n", channel, ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	printf("Channel %lu: 0x%x", channel, data);
	if (argc == 3) {
		printf("\n");
		return CMD_RET_SUCCESS;
	}

	if (data < min || data > max) {
		printf(" -> Out of range (%s)\n",
		       ax_adc_err_str(-AX_ADC_ERR_DATA_RANGE));
		return AX_ADC_ERR_DATA_RANGE;
	}
	printf(" -> Valid\n");

	return CMD_RET_SUCCESS;
}

static int do_ax_adc_multi(int argc, char *const argv[])
{
	unsigned int data[AX_SARADC_NUM_CHANNELS];
	unsigned int total, mask;
	unsigned int i;
	int ret;

	if (argc != 3)
		return CMD_RET_USAGE;

	if (ax_saradc_parse_total(argv[2], &total, &mask)) {
		printf("Invalid total channel (1..%d): %s\n",
		       AX_SARADC_NUM_CHANNELS, argv[2]);
		return AX_ADC_ERR_CHANNEL;
	}

	ret = ax_saradc_start_channels(mask);
	if (ret) {
		printf("Start channels failed: %s (%d)\n", ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	/* Results are packed in ascending channel order: data[i] = channel i */
	ret = ax_saradc_channels_data(mask, data);
	if (ret) {
		printf("Read channels failed: %s (%d)\n", ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	for (i = 0; i < total; i++)
		printf("Channel %u: 0x%x\n", i, data[i]);

	return CMD_RET_SUCCESS;
}

static int do_ax_adc_stop(int argc, char *const argv[])
{
	int ret;

	if (argc != 2)
		return CMD_RET_USAGE;

	ret = ax_saradc_stop();
	if (ret) {
		printf("Stop failed: %s (%d)\n", ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	return CMD_RET_SUCCESS;
}

int do_ax_adc(struct cmd_tbl *cmdtp, int flag, int argc, char *const argv[])
{
	if (argc < 2)
		return CMD_RET_USAGE;

	if (!strcmp(argv[1], "start"))
		return do_ax_adc_start(argc, argv);
	else if (!strcmp(argv[1], "single"))
		return do_ax_adc_single(argc, argv);
	else if (!strcmp(argv[1], "multi"))
		return do_ax_adc_multi(argc, argv);
	else if (!strcmp(argv[1], "stop"))
		return do_ax_adc_stop(argc, argv);

	return CMD_RET_USAGE;
}

U_BOOT_CMD(
	ax_saradc, 5, 0, do_ax_adc,
	"Axiado bare-metal SARADC diagnostics test",
	"start <total_channel> - Start channels 0..<total_channel>-1\n"
	"ax_saradc single <channel> [<min_val> <max_val>] - Read one channel; with a range, fail if the raw value is outside [min, max]\n"
	"ax_saradc multi <total_channel> - Read raw data of channels 0..<total_channel>-1\n"
	"ax_saradc stop - Power down the SARADC\n"
	"  <channel> and <total_channel> are decimal; <min_val>/<max_val> accept decimal or 0x hex"
);

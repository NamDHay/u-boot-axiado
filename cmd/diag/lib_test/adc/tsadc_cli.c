// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * U-Boot "ax_tsadc" command: temperature sensor ADC diagnostics.
 */

#include <command.h>
#include <dm.h>
#include <errno.h>
#include <stdio.h>
#include <vsprintf.h>
#include <linux/printk.h>

#include "ax_adc.h"
#include "ax_cmd_ret.h"

#define AX_TSADC_NUM_CHANNELS	4

static int ax_tsadc_parse_uint(const char *str, int base, unsigned long *val)
{
	char *endp;

	if (!*str)
		return -EINVAL;

	*val = simple_strtoul(str, &endp, base);

	return *endp ? -EINVAL : 0;
}

static int ax_tsadc_parse_channel(const char *str, unsigned long *channel)
{
	if (ax_tsadc_parse_uint(str, 10, channel) ||
	    *channel >= AX_TSADC_NUM_CHANNELS) {
		printf("Invalid channel (0..%d): %s\n",
		       AX_TSADC_NUM_CHANNELS - 1, str);
		return -EINVAL;
	}

	return 0;
}

static int do_ax_tsadc_start(int argc, char *const argv[])
{
	unsigned long channel;
	int ret;

	if (argc != 3)
		return CMD_RET_USAGE;

	if (ax_tsadc_parse_channel(argv[2], &channel))
		return AX_ADC_ERR_CHANNEL;

	ret = ax_tsadc_start_channel(channel);
	if (ret) {
		printf("Start channel %lu failed: %s (%d)\n", channel, ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	printf("Started channel %lu\n", channel);

	return CMD_RET_SUCCESS;
}

/* Read one channel; if min and max are given, check the raw value is within them */
static int do_ax_tsadc_single(int argc, char *const argv[])
{
	unsigned long channel, min, max;
	unsigned int data;
	int ret;

	/* <min> <max> are optional, but only as a pair */
	if (argc != 3 && argc != 5)
		return CMD_RET_USAGE;

	if (ax_tsadc_parse_channel(argv[2], &channel))
		return AX_ADC_ERR_CHANNEL;

	/* min/max accept decimal or 0x-prefixed hex */
	if (argc == 5 &&
	    (ax_tsadc_parse_uint(argv[3], 0, &min) ||
	     ax_tsadc_parse_uint(argv[4], 0, &max) || min > max)) {
		printf("Invalid range: %s %s\n", argv[3], argv[4]);
		return AX_ADC_ERR_DATA_RANGE;
	}

	ret = ax_tsadc_start_channel(channel);
	if (ret) {
		printf("Start channel %lu failed: %s (%d)\n", channel, ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	ret = ax_tsadc_channel_data(channel, &data);
	if (ret) {
		printf("Read channel %lu failed: %s (%d)\n", channel, ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	printf("Channel %lu: 0x%x (%u)", channel, data, data);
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

/* Read every channel, print the raw values, fail if any channel fails */
static int do_ax_tsadc_all(int argc, char *const argv[])
{
	unsigned int data;
	int ch, ret, fail = 0;

	if (argc != 2)
		return CMD_RET_USAGE;

	for (ch = 0; ch < AX_TSADC_NUM_CHANNELS; ch++) {
		ret = ax_tsadc_start_channel(ch);
		if (!ret)
			ret = ax_tsadc_channel_data(ch, &data);
		if (ret) {
			printf("Channel %d: read failed: %s (%d)\n", ch, ax_adc_err_str(ret), ret);
			if (!fail)
				fail = ret;
			continue;
		}
		printf("Channel %d: 0x%x (%u)\n", ch, data, data);
	}

	return fail ? ax_cmd_ret(fail) : CMD_RET_SUCCESS;
}

static int do_ax_tsadc_stop(int argc, char *const argv[])
{
	int ret;

	if (argc != 2)
		return CMD_RET_USAGE;

	ret = ax_tsadc_stop();
	if (ret) {
		printf("Stop failed: %s (%d)\n", ax_adc_err_str(ret), ret);
		return ax_cmd_ret(ret);
	}

	return CMD_RET_SUCCESS;
}

int do_ax_tsadc(struct cmd_tbl *cmdtp, int flag, int argc, char *const argv[])
{
	if (argc < 2)
		return CMD_RET_USAGE;

	if (!strcmp(argv[1], "start"))
		return do_ax_tsadc_start(argc, argv);
	else if (!strcmp(argv[1], "single"))
		return do_ax_tsadc_single(argc, argv);
	else if (!strcmp(argv[1], "all"))
		return do_ax_tsadc_all(argc, argv);
	else if (!strcmp(argv[1], "stop"))
		return do_ax_tsadc_stop(argc, argv);

	return CMD_RET_USAGE;
}

U_BOOT_CMD(
	ax_tsadc, 5, 0, do_ax_tsadc,
	"Axiado bare-metal TSADC (temperature sensor) diagnostics test",
	"start <channel> - Enable the temperature sensor of <channel>\n"
	"ax_tsadc single <channel> [<min_val> <max_val>] - Read one channel; with a range, fail if the raw value is outside [min, max]\n"
	"ax_tsadc all - Read raw data of all channels\n"
	"ax_tsadc stop - Power down the TSADC\n"
	"  <channel> is decimal (0..3); <min_val>/<max_val> accept decimal or 0x hex"
);

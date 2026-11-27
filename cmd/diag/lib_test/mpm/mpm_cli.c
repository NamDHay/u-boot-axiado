// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <command.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <vsprintf.h>
#include <linux/string.h>

#include "ax_i2c.h"
#include "ax_i3c.h"

/* MPM3695 (MPS PMBus power module), standard PMBus command codes */
#define MPM_I2C_SPEED		100000
#define MPM_I3C_SLOT		11

#define PMBUS_VOUT_MODE		0x20
#define PMBUS_READ_VIN		0x88
#define PMBUS_READ_VOUT		0x8B
#define PMBUS_READ_IOUT		0x8C
#define PMBUS_READ_TEMP1	0x8D

enum ax_mpm_bus_type {
	AX_MPM_BUS_I2C = 0,
	AX_MPM_BUS_I3C,
};

struct ax_mpm_dev {
	enum ax_mpm_bus_type type;
	uint bus;
	uint addr;
};

static int ax_mpm_init_bus(struct ax_mpm_dev *dev)
{
	int ret;

	switch (dev->type) {
	case AX_MPM_BUS_I2C:
		return ax_i2c_set_bus_speed(dev->bus, MPM_I2C_SPEED);
	case AX_MPM_BUS_I3C:
		ret = ax_i3c_bus_init(dev->bus);
		if (ret)
			return ret;
		return ax_i3c_attach_dev(dev->bus, dev->addr, MPM_I3C_SLOT);
	default:
		return -EINVAL;
	}
}

static int ax_mpm_read(struct ax_mpm_dev *dev, uint reg, uint len, u8 *buf)
{
	switch (dev->type) {
	case AX_MPM_BUS_I2C:
		return ax_i2c_read(dev->bus, dev->addr, reg, len, buf);
	case AX_MPM_BUS_I3C:
		return ax_i3c_read(dev->bus, dev->addr, reg, len, buf);
	default:
		return -EINVAL;
	}
}

static int ax_mpm_read_word(struct ax_mpm_dev *dev, uint reg, u16 *val)
{
	u8 buf[2];
	int ret;

	ret = ax_mpm_read(dev, reg, sizeof(buf), buf);
	if (ret) {
		printf("MPM3695: read reg 0x%02x failed (bus=%u addr=0x%x ret=%d)\n",
		       reg, dev->bus, dev->addr, ret);
		return ret;
	}
	*val = (u16)(buf[1] << 8) | buf[0];	/* PMBus is little-endian */
	return 0;
}

/* PMBus LINEAR11 -> milli-units */
static int pmbus_l11_to_milli(u16 raw)
{
	int exp = (raw >> 11) & 0x1f;
	int mant = raw & 0x7ff;

	if (exp & 0x10)
		exp -= 32;
	if (mant & 0x400)
		mant -= 2048;

	if (exp >= 0)
		return (mant * 1000) << exp;
	return (mant * 1000) >> -exp;
}

/* PMBus LINEAR16 -> milli-units; exponent comes from VOUT_MODE[4:0] */
static int pmbus_l16_to_milli(u16 raw, u8 mode)
{
	int exp = mode & 0x1f;

	if (exp & 0x10)
		exp -= 32;
	if (exp >= 0)
		return (int)(((u64)raw * 1000) << exp);
	return (int)(((u64)raw * 1000) >> -exp);
}

static void ax_mpm_print(const char *name, int milli, const char *unit)
{
	int a = milli < 0 ? -milli : milli;

	printf("MPM3695 %-12s: %s%d.%03d %s\n", name, milli < 0 ? "-" : "",
	       a / 1000, a % 1000, unit);
}

static int ax_mpm_report(struct ax_mpm_dev *dev)
{
	u16 raw;
	u8 mode;
	int ret;

	/* Temperature */
	ret = ax_mpm_read_word(dev, PMBUS_READ_TEMP1, &raw);
	if (ret)
		return ret;
	ax_mpm_print("Temperature", pmbus_l11_to_milli(raw), "C");

	/* IN1: input voltage */
	ret = ax_mpm_read_word(dev, PMBUS_READ_VIN, &raw);
	if (ret)
		return ret;
	ax_mpm_print("IN1", pmbus_l11_to_milli(raw), "V");

	/* IN2: output voltage (LINEAR16) */
	ret = ax_mpm_read(dev, PMBUS_VOUT_MODE, 1, &mode);
	if (ret) {
		printf("MPM3695: read VOUT_MODE failed (ret=%d)\n", ret);
		return ret;
	}
	ret = ax_mpm_read_word(dev, PMBUS_READ_VOUT, &raw);
	if (ret)
		return ret;
	ax_mpm_print("IN2", pmbus_l16_to_milli(raw, mode), "V");

	/* Current */
	ret = ax_mpm_read_word(dev, PMBUS_READ_IOUT, &raw);
	if (ret)
		return ret;
	ax_mpm_print("Current", pmbus_l11_to_milli(raw), "A");

	return 0;
}

static int do_ax_mpm(struct cmd_tbl *cmdtp, int flag, int argc,
		     char *const argv[])
{
	struct ax_mpm_dev dev;
	char *endp;

	if (argc < 5 || strcmp(argv[1], "read"))
		return CMD_RET_USAGE;

	if (!strcmp(argv[2], "i2c")) {
		dev.type = AX_MPM_BUS_I2C;
	} else if (!strcmp(argv[2], "i3c")) {
		dev.type = AX_MPM_BUS_I3C;
	} else {
		printf("Mode not found\n");
		return CMD_RET_USAGE;
	}
	dev.bus = simple_strtoul(argv[3], &endp, 10);
	dev.addr = simple_strtoul(argv[4], &endp, 16);

	if (ax_mpm_init_bus(&dev)) {
		printf("MPM3695: bus init failed\n");
		return CMD_RET_FAILURE;
	}

	return ax_mpm_report(&dev) ? CMD_RET_FAILURE : CMD_RET_SUCCESS;
}

U_BOOT_CMD(
	ax_mpm, 5, 1, do_ax_mpm,
	"Axiado bare-metal MPM3695 (PMBus) diagnostics test",
	"read <i2c|i3c> <bus> <address>\n"
	"    - read Temperature, IN1 (VIN), IN2 (VOUT) and Current\n"
);

// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <command.h>
#include <dm.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <malloc.h>
#include <vsprintf.h>

#include "ax_cmd_ret.h"
#include "ax_i2c.h"
#include "ax_i3c.h"

#define INA232_I2C_SPEED 100000
#define INA232_VOL_REG 0x2

static int ax_ina232_get_voltage(struct ax_i2c_client *dev,
                                int *mV)
{
    int ret;
    u8 buf[2];
    u16 raw;

    if (!dev || !mV)
        return -EINVAL;

    ret = ax_i2c_client_read(dev, INA232_VOL_REG, sizeof(buf), buf);
    if (ret) {
        printf("INA232: failed to read voltage "
               "(bus=%u addr=0x%x ret=%d)\n", 
                dev->bus, dev->addr, ret);
        return ret;
    }

    raw = (u16)(buf[0] << 8) | buf[1];
    *mV = raw * 16 / 10;

    return 0;
}

static int do_ax_ina(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    char *endp;
    struct ax_i2c_client ina = {
        .speed_hz = INA232_I2C_SPEED,
        .i3c_slot = AX_I3C_DEFAULT_SLOT,
    };
    unsigned long min, max;
    int mV;
    int ret;

    /* <min> <max> are optional, but only as a pair */
    if (argc != 5 && argc != 7)
        return CMD_RET_USAGE;

    if (!strncmp(argv[2], "i2c", 3)) {
        ina.type = AX_CLIENT_BUS_I2C;
    } else if (!strncmp(argv[2], "i3c", 3)) {
        ina.type = AX_CLIENT_BUS_I3C;
    } else {
        printf("Mode not found\n");
        return CMD_RET_USAGE;
    }
    ina.bus = simple_strtol(argv[3], &endp, 10);
    ina.addr = simple_strtol(argv[4], &endp, 16);

    if (argc == 7 &&
        (strict_strtoul(argv[5], 10, &min) ||
         strict_strtoul(argv[6], 10, &max) || min > max)) {
        printf("Invalid range: %s %s\n", argv[5], argv[6]);
        return CMD_RET_USAGE;
    }

    ret = ax_i2c_client_init(&ina);
    if (ret) {
        printf("ina75 initialized failed\n");
        return CMD_RET_FAILURE;
    }
    
    ret = ax_ina232_get_voltage(&ina, &mV);
    if (ret) {
        return CMD_RET_FAILURE;
    }

    if (mV < 0) {
        printf("INA232(0x%02X) Voltage : -%d.%03d V", ina.addr,
                            (-mV) / 1000, (-mV) % 1000);
    } else {
        printf("INA232(0x%02X) Voltage : %d.%03d V", ina.addr, 
                            mV / 1000, mV % 1000);
    }

    if (argc == 5) {
        printf("\n");
        return CMD_RET_SUCCESS;
    }

    if (mV < min || mV > max) {
        printf(" -> Out of range\n");
        return ax_cmd_ret(-ERANGE);
    }
    printf(" -> Valid\n");

    return CMD_RET_SUCCESS;
}

U_BOOT_CMD(
        ax_ina, 16, 1, do_ax_ina,
        "Axiado bare-metal INA232 diagnostics test",
        "read <i2c|i3c> <bus> <address> [<min> <max>]\n"
        "    - read INA232 Voltage; with a range, fail if it is outside [min, max]\n"
        "      <min>/<max> are in mV (decimal)\n"
        );


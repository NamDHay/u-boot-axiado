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

#define TMP75_I2C_SPEED 100000
#define TMP75_REG_TEMP 0x0

static int ax_tmp75_get_temp(struct ax_i2c_client *dev,
                                int *temp_mC)
{
    int ret;
    u8 buf[2];
    u16 raw;
    s16 temp_raw;

    if (!dev || !temp_mC)
        return -EINVAL;

    ret = ax_i2c_client_read(dev, TMP75_REG_TEMP, sizeof(buf), buf);
    if (ret) {
        printf("TMP75: failed to read temperature "
               "(bus=%u addr=0x%x ret=%d)\n", 
                dev->bus, dev->addr, ret);
        return ret;
    }

    raw = (u16)(buf[0] << 8) | buf[1];
    temp_raw = (s16)raw >> 4;
    *temp_mC = temp_raw * 625 / 10;

    return 0;
}

/* Parse a limit in whole degrees C, may be negative */
static int ax_tmp75_parse_limit(const char *str, long *mC)
{
    bool neg = *str == '-';
    unsigned long val;

    if (strict_strtoul(str + neg, 10, &val))
        return -EINVAL;

    *mC = (neg ? -(long)val : (long)val) * 1000;

    return 0;
}

static int do_ax_temp(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    char *endp;
    struct ax_i2c_client tmp = {
        .speed_hz = TMP75_I2C_SPEED,
        .i3c_slot = AX_I3C_DEFAULT_SLOT,
    };
    long min, max;
    int temp_mC;
    int ret;

    /* <min> <max> are optional, but only as a pair */
    if (argc != 5 && argc != 7)
        return CMD_RET_USAGE;

    if (!strncmp(argv[2], "i2c", 3)) {
        tmp.type = AX_CLIENT_BUS_I2C;
    } else if (!strncmp(argv[2], "i3c", 3)) {
        tmp.type = AX_CLIENT_BUS_I3C;
    } else {
        printf("Mode not found\n");
        return CMD_RET_USAGE;
    }
    tmp.bus = simple_strtol(argv[3], &endp, 10);
    tmp.addr = simple_strtol(argv[4], &endp, 16);

    if (argc == 7 &&
        (ax_tmp75_parse_limit(argv[5], &min) ||
         ax_tmp75_parse_limit(argv[6], &max) || min > max)) {
        printf("Invalid range: %s %s\n", argv[5], argv[6]);
        return CMD_RET_USAGE;
    }

    ret = ax_i2c_client_init(&tmp);
    if (ret) {
        printf("TMP75 initialized failed\n");
        return CMD_RET_FAILURE;
    }
    
    ret = ax_tmp75_get_temp(&tmp, &temp_mC);
    if (ret) {
        return CMD_RET_FAILURE;
    }

    if (temp_mC < 0) {
        printf("TMP75(0x%02X) Temperature : -%d.%03d C", tmp.addr,
                            (-temp_mC) / 1000, (-temp_mC) % 1000);
    } else {
        printf("TMP75(0x%02X) Temperature : %d.%03d C", tmp.addr, 
                            temp_mC / 1000, temp_mC % 1000);
    }

    if (argc == 5) {
        printf("\n");
        return CMD_RET_SUCCESS;
    }

    if (temp_mC < min || temp_mC > max) {
        printf(" -> Out of range\n");
        return ax_cmd_ret(-ERANGE);
    }
    printf(" -> Valid\n");

    return CMD_RET_SUCCESS;
}

U_BOOT_CMD(
        ax_temp, 16, 1, do_ax_temp,
        "Axiado bare-metal TMP75 diagnostics test",
        "read <i2c|i3c> <bus> <address> [<min> <max>]\n"
        "    - read TMP75 temperature; with a range, fail if it is outside [min, max]\n"
        "      <min>/<max> are in whole degrees C (decimal, may be negative)\n"
        );

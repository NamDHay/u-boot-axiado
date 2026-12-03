// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <command.h>
#include <vsprintf.h>
#include <malloc.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/string.h>

#include "ax_eeprom.h"
#include "ax_cmd_ret.h"

static void ax_eeprom_print_buffer(uint offset, const u8 *buf, uint len)
{
    uint i;

    for (i = 0; i < len; i++) {
        if ((i % 16) == 0)
            printf("%08x: ", offset + i);

        printf("%02x ", buf[i]);

        if ((i % 16) == 15 || i == len - 1)
            printf("\n");
    }
}

static int ax_eeprom_cmd_read(struct ax_i2c_client *dev, uint offset, uint len)
{
    u8 *buf;
    int ret;

    if (!len || len > AX_EEPROM_MAX_RW_SIZE) {
        printf("Invalid read length: %u\n", len);
        return -AX_EEPROM_ERR_INVALID_PARAM;
    }

    buf = calloc(1, len);
    if (!buf)
        return -ENOMEM;

    ret = ax_eeprom_read(dev, offset, len, buf);
    if (ret)
        printf("EEPROM read failed: %s (%d)\n", ax_eeprom_err_str(ret), ret);
    else
        ax_eeprom_print_buffer(offset, buf, len);

    free(buf);

    return ret;
}

static int ax_eeprom_cmd_write(struct ax_i2c_client *dev, uint offset,
                               int argc, char *const argv[])
{
    u8 *buf;
    int i, ret;

    if (argc <= 0)
        return -AX_EEPROM_ERR_INVALID_PARAM;

    if (argc > AX_EEPROM_MAX_RW_SIZE) {
        printf("Write size too large: %d\n", argc);
        return -AX_EEPROM_ERR_CAPACITY;
    }

    buf = malloc(argc);
    if (!buf)
        return -ENOMEM;

    for (i = 0; i < argc; i++)
        buf[i] = simple_strtoul(argv[i], NULL, 16);

    ret = ax_eeprom_write(dev, offset, argc, buf);
    if (ret)
        printf("EEPROM write failed: %s (%d)\n", ax_eeprom_err_str(ret), ret);
    else
        printf("EEPROM write success\n");

    free(buf);

    return ret;
}

static int do_ax_eeprom(struct cmd_tbl *cmdtp,
                        int flag,
                        int argc,
                        char *const argv[])
{
    struct ax_i2c_client dev = {
        .speed_hz = AX_EEPROM_I2C_SPEED,
    };
    const char *cmd;
    char *endp;
    uint offset;
    uint len;
    int ret;

    if (argc < 6)
        return CMD_RET_USAGE;

    cmd = argv[1];

    if (!strncmp(argv[2], "i2c", 3)) {
        dev.type = AX_CLIENT_BUS_I2C;
    } else if (!strncmp(argv[2], "i3c", 3)) {
        dev.type = AX_CLIENT_BUS_I3C;
    } else {
        printf("Mode not found\n");
        return CMD_RET_USAGE;
    }

    dev.bus = simple_strtoul(argv[3], &endp, 10);
    dev.addr = simple_strtoul(argv[4], &endp, 16);
    offset = simple_strtoul(argv[5], &endp, 16);

    ret = ax_eeprom_init(&dev);
    if (ret) {
        printf("EEPROM bus initialization failed: %s (%d)\n",
               ax_eeprom_err_str(ret), ret);
        return ax_cmd_ret(ret);
    }

    if (!strcmp(cmd, "read") ||
        !strcmp(cmd, "dump")) {

        if (argc < 7)
            return CMD_RET_USAGE;

        len = simple_strtoul(argv[6], &endp, 16);

        if (*endp) {
            printf("Invalid length: %s\n", argv[6]);
            return CMD_RET_USAGE;
        }

        ret = ax_eeprom_cmd_read(&dev,
                                 offset,
                                 len);

        if (ret)
            return ax_cmd_ret(ret);

        return CMD_RET_SUCCESS;
    }

    if (!strcmp(cmd, "write")) {

        if (argc < 7)
            return CMD_RET_USAGE;

        ret = ax_eeprom_cmd_write(&dev,
                                  offset,
                                  argc - 6,
                                  &argv[6]);

        if (ret)
            return ax_cmd_ret(ret);

        return CMD_RET_SUCCESS;
    }

    if (!strcmp(cmd, "memtest")) {
        uint loops = 1;
        uint page = AX_EEPROM_MT_DEF_PAGE;

        if (argc < 7)
            return CMD_RET_USAGE;

        len = simple_strtoul(argv[6], &endp, 16);
        if (*endp) {
            printf("Invalid length: %s\n", argv[6]);
            return CMD_RET_USAGE;
        }

        if (argc > 7)
            loops = simple_strtoul(argv[7], NULL, 10);
        if (argc > 8)
            page = simple_strtoul(argv[8], NULL, 10);
        if (!loops)
            loops = 1;

        ret = ax_eeprom_memtest(&dev, offset, len, loops, page);

        return ret ? ax_cmd_ret(ret) : CMD_RET_SUCCESS;
    }

    printf("Unknown command: %s\n", cmd);

    return CMD_RET_USAGE;
}

U_BOOT_CMD(
    ax_eeprom,
    32,
    1,
    do_ax_eeprom,
    "Axiado EEPROM diagnostics test",
    "read <i2c|i3c> <bus> <addr> <offset> <len>\n"
    "    - Read EEPROM data\n"
    "\n"
    "ax_eeprom dump <i2c|i3c> <bus> <addr> <offset> <len>\n"
    "    - Dump EEPROM data\n"
    "\n"
    "ax_eeprom write <i2c|i3c> <bus> <addr> <offset> <data...>\n"
    "    - Write EEPROM data\n"
    "\n"
    "ax_eeprom memtest <i2c|i3c> <bus> <addr> <offset> <len> [loops] [page]\n"
    "    - Non-destructive memory test (backup, write/verify patterns\n"
    "      0x00/0xff/0x55/0xaa/addr/~addr, restore). offset/len in hex,\n"
    "      offset+len <= 0x100; loops (default 1) and page size in bytes\n"
    "      (default 8) in decimal\n"
);

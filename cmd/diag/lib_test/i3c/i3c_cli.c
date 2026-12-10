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

#include "ax_i3c.h"
#include "ax_cmd_ret.h"


/* Device slot the CLI uses for the legacy I2C device it talks to */
#define I3C_CLI_SLOT    AX_I3C_DEFAULT_SLOT

/* Look up the bus state for the <bus> argument; prints on a bad number */
static struct ax_i3c_bus *ax_i3c_cli_bus(const char *bus_arg)
{
    struct ax_i3c_bus *bus;

    bus = ax_i3c_get_bus(simple_strtoul(bus_arg, NULL, 10));
    if (!bus)
        printf("Invalid I3C bus: %s (max %d)\n", bus_arg,
               AX_I3C_MAX_BUS - 1);

    return bus;
}

static int ax_i3c_cli_parse_mode(const char *arg, enum i3c_bus_mode *mode)
{
    if (!strcmp(arg, "pure"))
        *mode = I3C_BUS_MODE_PURE;
    else if (!strcmp(arg, "fast"))
        *mode = I3C_BUS_MODE_MIXED_FAST;
    else if (!strcmp(arg, "limited"))
        *mode = I3C_BUS_MODE_MIXED_LIMITED;
    else if (!strcmp(arg, "slow"))
        *mode = I3C_BUS_MODE_MIXED_SLOW;
    else
        return -EINVAL;

    return 0;
}

static int do_ax_i3c_init(struct cmd_tbl *cmdtp, int flag,
                          int argc, char *const argv[])
{
    struct ax_i3c_bus *bus;
    enum i3c_bus_mode mode;
    int ret;

    if (argc < 2 || argc > 5)
        return CMD_RET_USAGE;

    bus = ax_i3c_cli_bus(argv[1]);
    if (!bus)
        return CMD_RET_USAGE;

    /* Arguments left out keep the bus's current setting */
    if (argc > 2) {
        if (ax_i3c_cli_parse_mode(argv[2], &mode)) {
            printf("Invalid I3C bus mode: %s\n", argv[2]);
            return CMD_RET_USAGE;
        }
        bus->mode = mode;
    }
    if (argc > 3)
        bus->scl_rate.i3c = simple_strtoul(argv[3], NULL, 10);
    if (argc > 4)
        bus->scl_rate.i2c = simple_strtoul(argv[4], NULL, 10);

    ret = ax_i3c_bus_init(bus);
    if (ret) {
        printf("I3C: bus init failed: bus=%d ret=%d (%s)\n",
               bus->id, ret, ax_i3c_err_str(ret));
        return ax_cmd_ret(ret);
    }

    printf("I3C: bus %d initialized: mode=%s i3c=%lu Hz i2c=%lu Hz\n",
           bus->id, ax_i3c_bus_mode_str(bus->mode),
           bus->scl_rate.i3c, bus->scl_rate.i2c);

    return CMD_RET_SUCCESS;
}

static int do_ax_i3c_list(struct cmd_tbl *cmdtp, int flag,
                          int argc, char *const argv[])
{
    struct ax_i3c_bus *bus;
    uint addr;
    int found = 0;

    if (argc != 2)
        return CMD_RET_USAGE;

    bus = ax_i3c_cli_bus(argv[1]);
    if (!bus)
        return CMD_RET_USAGE;

    printf("I3C%d: mode=%s i3c=%lu Hz i2c=%lu Hz\n", bus->id,
           ax_i3c_bus_mode_str(bus->mode),
           bus->scl_rate.i3c, bus->scl_rate.i2c);

    for (addr = 0; addr <= I2C_MAX_ADDR; addr++) {
        switch (ax_i3c_bus_get_addr_slot_status(bus, addr)) {
        case AX_I3C_ADDR_SLOT_I2C_DEV:
            printf("  0x%02x i2c\n", addr);
            break;
        case AX_I3C_ADDR_SLOT_I3C_DEV:
            printf("  0x%02x i3c\n", addr);
            break;
        case AX_I3C_ADDR_SLOT_RSVD:
            printf("  0x%02x reserved\n", addr);
            break;
        default:
            continue;
        }
        found++;
    }

    printf("%d address(es) in use\n", found);

    return CMD_RET_SUCCESS;
}

static int do_ax_i3c_scan(struct cmd_tbl *cmdtp, int flag,
                          int argc, char *const argv[])
{
    uint addr;
    int ret;
    int found = 0;
    struct ax_i3c_bus *bus;
    u8 val;

    if (argc != 2)
        return CMD_RET_USAGE;

    bus = ax_i3c_cli_bus(argv[1]);
    if (!bus)
        return CMD_RET_USAGE;

    printf("Scanning legacy I2C devices on I3C bus...\n");

    /*
     * Legacy I2C 7-bit address range.
     */
    for (addr = 0; addr < 128; addr++) {
        ax_i3c_detach_dev(bus, I3C_CLI_SLOT);
        ax_i3c_attach_dev(bus, addr, I3C_CLI_SLOT);
        ret = ax_i3c_read(bus, addr, 0, 1, &val);

        if (ret == 0) {
            printf("0x%02x ", addr);
            found++;

            if ((found % 8) == 0)
                printf("\n");
        }
    }

    /* Leave no probe address behind in the slot */
    ax_i3c_detach_dev(bus, I3C_CLI_SLOT);

    if (found % 8)
        printf("\n");

    printf("Found %d legacy I2C device(s)\n", found);

    return CMD_RET_SUCCESS;
}

static int do_ax_i3c_daa(struct cmd_tbl *cmdtp, int flag,
                         int argc, char *const argv[])
{
    int ret;
    struct ax_i3c_bus *bus;

    if (argc != 2)
        return CMD_RET_USAGE;

    bus = ax_i3c_cli_bus(argv[1]);
    if (!bus)
        return CMD_RET_USAGE;

    ret = ax_i3c_do_daa(bus);
    if (ret) {
        printf("I3C: DAA failed: ret=%d (%s)\n", ret, ax_i3c_err_str(ret));
        return ax_cmd_ret(ret);
    }

    printf("I3C: DAA completed successfully\n");

    return CMD_RET_SUCCESS;
}

static int do_ax_i3c_read(struct cmd_tbl *cmdtp, int flag,
                          int argc, char *const argv[])
{
    uint slv_addr;
    uint reg;
    uint len;
    u8 *buf;
    uint i;
    struct ax_i3c_bus *bus;
    int ret;

    if (argc != 5)
        return CMD_RET_USAGE;

    bus = ax_i3c_cli_bus(argv[1]);
    if (!bus)
        return CMD_RET_USAGE;

    slv_addr = hextoul(argv[2], NULL);
    reg      = hextoul(argv[3], NULL);
    len      = hextoul(argv[4], NULL);

    if (slv_addr > 0x7f) {
        printf("Invalid I3C slave address: 0x%x\n", slv_addr);
        return CMD_RET_USAGE;
    }

    if (len == 0) {
        printf("Length must be > 0\n");
        return CMD_RET_USAGE;
    }

    buf = malloc(len);
    if (!buf) {
        printf("I3C: cannot allocate %u bytes\n", len);
        return CMD_RET_FAILURE;
    }

    ax_i3c_attach_dev(bus, slv_addr, I3C_CLI_SLOT);

    memset(buf, 0, len);

    ret = ax_i3c_read(bus, slv_addr, reg, len, buf);
    if (ret) {
        printf("I3C%d READ failed: addr=0x%02x reg=0x%x "
               "len=%u ret=%d (%s)\n",
               bus->id, slv_addr, reg, len, ret, ax_i3c_err_str(ret));

        free(buf);
        return ax_cmd_ret(ret);
    }

    printf("I3C%d READ: addr=0x%02x reg=0x%x len=%u\n",
           bus->id, slv_addr, reg, len);

    for (i = 0; i < len; i++) {
        if ((i % 16) == 0)
            printf("%04x: ", reg + i);

        printf("%02x ", buf[i]);

        if ((i % 16) == 15 || i == len - 1)
            printf("\n");
    }

    free(buf);

    return CMD_RET_SUCCESS;
}

static int do_ax_i3c_write(struct cmd_tbl *cmdtp, int flag,
                           int argc, char *const argv[])
{
    uint slv_addr;
    uint reg;
    uint len;
    u8 *buf;
    uint i;
    int ret;
    struct ax_i3c_bus *bus;

    if (argc < 5)
        return CMD_RET_USAGE;

    bus = ax_i3c_cli_bus(argv[1]);
    if (!bus)
        return CMD_RET_USAGE;

    slv_addr = hextoul(argv[2], NULL);
    reg      = hextoul(argv[3], NULL);

    if (slv_addr > 0x7f) {
        printf("Invalid I3C slave address: 0x%x\n", slv_addr);
        return CMD_RET_USAGE;
    }

    len = argc - 4;

    buf = malloc(len);
    if (!buf) {
        printf("I3C: cannot allocate %u bytes\n", len);
        return CMD_RET_FAILURE;
    }

    ax_i3c_attach_dev(bus, slv_addr, I3C_CLI_SLOT);

    for (i = 0; i < len; i++)
        buf[i] = hextoul(argv[i + 4], NULL);

    ret = ax_i3c_write(bus, slv_addr, reg, len, buf);
    if (ret) {
        printf("I3C WRITE failed: addr=0x%02x reg=0x%x "
               "len=%u ret=%d (%s)\n",
               slv_addr, reg, len, ret, ax_i3c_err_str(ret));

        free(buf);
        return ax_cmd_ret(ret);
    }

    printf("I3C WRITE: addr=0x%02x reg=0x%x len=%u\n",
           slv_addr, reg, len);

    printf("Data: ");
    for (i = 0; i < len; i++)
        printf("%02x ", buf[i]);
    printf("\n");

    free(buf);

    return CMD_RET_SUCCESS;
}

static int do_ax_i3c(struct cmd_tbl *cmdtp, int flag,
                     int argc, char *const argv[])
{
    if (argc < 2)
        return CMD_RET_USAGE;

    if (!strcmp(argv[1], "init"))
        return do_ax_i3c_init(cmdtp, flag,
                              argc - 1, &argv[1]);

    if (!strcmp(argv[1], "list"))
        return do_ax_i3c_list(cmdtp, flag,
                              argc - 1, &argv[1]);

    if (!strcmp(argv[1], "scan"))
        return do_ax_i3c_scan(cmdtp, flag,
                              argc - 1, &argv[1]);

    if (!strcmp(argv[1], "daa"))
        return do_ax_i3c_daa(cmdtp, flag,
                             argc - 1, &argv[1]);

    if (!strcmp(argv[1], "read"))
        return do_ax_i3c_read(cmdtp, flag,
                              argc - 1, &argv[1]);

    if (!strcmp(argv[1], "write"))
        return do_ax_i3c_write(cmdtp, flag,
                               argc - 1, &argv[1]);

    return CMD_RET_USAGE;
}


U_BOOT_CMD(
    ax_i3c, 16, 1, do_ax_i3c,
    "Axiado bare-metal I3C diagnostics test",
    "init <bus> [pure|fast|limited|slow] [i3c_hz] [i2c_hz]\n"
    "    - initialize I3C bus (arguments left out keep the current setting)\n"
    "ax_i3c list <bus>\n"
    "    - show the bus mode, SCL rates and attached addresses\n"
    "scan <bus>\n"
    "    - scan legacy I2C devices on the I3C bus\n"
    "daa <bus>\n"
    "    - perform Dynamic Address Assignment\n"
    "read <bus> <addr> <reg> <len>\n"
    "    - read data from I3C device\n"
    "write <bus> <addr> <reg> <data> [data ...]\n"
    "    - write data to I3C device\n"
);

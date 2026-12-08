// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */
#include <command.h>
#include <dm.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/types.h>
#include <stdio.h>
#include <stdbool.h>
#include <malloc.h>
#include <display_options.h>
#include <console.h>
#include <linux/sizes.h>

#ifndef PCI_HEADER_TYPE_MULTI_FUNCTION
#define PCI_HEADER_TYPE_MULTI_FUNCTION	0x80
#endif

#include "ax_pcie.h"
#include "ax_pcie_conf.h"
#include "ax_cmd_ret.h"
#include "ax_mmu.h"

#define AX_PCIE_MODE_EP		0
#define AX_PCIE_MODE_RC		1

static struct ax_pcie_msi msi;

static int ax_pcie_parse_bdf(const char *str, u8 *bus, u8 *dev, u8 *func)
{
    char *end;
    ulong val;

    /* Bus */
    val = simple_strtoul(str, &end, 16);
    if (*end != '.')
        return -AX_PCIE_ERR_INVALID_PARAM;

    if (val > 0xff)
        return -AX_PCIE_ERR_INVALID_PARAM;

    *bus = val;

    /* Device */
    str = end + 1;
    val = simple_strtoul(str, &end, 16);
    if (*end != '.')
        return -AX_PCIE_ERR_INVALID_PARAM;

    if (val > 0x1f)
        return -AX_PCIE_ERR_INVALID_PARAM;

    *dev = val;

    /* Function */
    str = end + 1;
    val = simple_strtoul(str, &end, 16);

    if (*end != '\0')
        return -AX_PCIE_ERR_INVALID_PARAM;

    if (val > 0x7)
        return -AX_PCIE_ERR_INVALID_PARAM;

    *func = val;

    return 0;
}

static void pcie_cli_msi_handle(void *arg)
{
    struct ax_pcie_msi *msi = arg;
    printf("%s - Receive MSI%d: \n\taddr = 0x%llx, \n\tdata = 0x%x\n", 
            __func__, msi->vector, msi->address, msi->data);
}

/*
 * ax_pcie init <port> <speed>      (Root Complex)
 * ax_pcie_ep init <port> <speed>   (Endpoint)
 *
 * The subcommand handler gets argv[0] == "init", not the parent command
 * name, so the mode is chosen by the entry point below, not by argv[0].
 */
static int ax_pcie_do_init(int argc, char *const argv[], unsigned int mode)
{
    int ret;
    unsigned int port;
    unsigned int speed;
    u8 dev, func;
    char *endp;

    if (argc < 3)
        return CMD_RET_USAGE;

    port = simple_strtol(argv[1], &endp, 16);
    speed = simple_strtol(argv[2], &endp, 16);

    ret = ax_pcie_init(port, mode, speed);
    if (ret) {
        printf("PCIe_x%d init failed: %s (%d)\n", port, ax_pcie_err_str(ret), ret);
        return ax_cmd_ret(ret);
    }

    printf("PCIe_x%d init successed\n", port);

    if (mode == AX_PCIE_MODE_EP)
        return CMD_RET_SUCCESS;

    /* Root Port side; a port without the DLF capability has nothing to enable */
    /* ret = ax_pcie_enable_datalink_feature(port, 0, 0, 0); */
    /* if (ret && ret != -AX_PCIE_ERR_CAPABILITY) { */
    /*     printf("PCIe_x%d enable datalink feature failed: %s (%d)\n", port, ax_pcie_err_str(ret), ret); */
    /*     return ax_cmd_ret(ret); */
    /* } */

    u32 hdr = 0;
    u8 nfunc = 1;

    /* Function 0 always exists; its header type says if there are more */
    ret = ax_pcie_wait_device_ready(port, 1, dev, 0,
            PCIE_EP_READY_TIMEOUT_MS);
    if (ret)
        return ax_cmd_ret(ret);

    /* Header type is bits 23:16 of dword 0x0c; bit 7 = multi-function */
    ret = ax_pcie_cfg_read(port, 1, dev, 0, PCI_CACHE_LINE_SIZE, &hdr);
    if (!ret && (hdr & (PCI_HEADER_TYPE_MULTI_FUNCTION << 16)))
        nfunc = PCI_MAX_PCI_FUNCTIONS;

    printf("PCIe_x%d %02x:%02x is %s-function\n", port, 1, dev,
            nfunc > 1 ? "multi" : "single");

    for (func = 0; func < nfunc; func++) {
        if (func) {
            ret = ax_pcie_wait_device_ready(port, 1, dev, func,
                    PCIE_EP_READY_TIMEOUT_MS);
            if (ret)
                continue;
        }

        ret = ax_pcie_init_ep_bars(port, 1, dev, func);
        if (ret) {
            printf("Failed to assign bars: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        ret = ax_pcie_ep_enable_aer(port, 1, dev, func);
        if (ret) {
            printf("Failed to enable AER: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        ret = ax_pcie_enable_datalink_feature(port, 1, dev, func);
        if (ret && ret != -AX_PCIE_ERR_CAPABILITY) {
            printf("Failed to enable datalink feature: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        ax_pcie_print_header(port, 1, dev, func);

        printf("\nPCIe BAR initialization for %02x:%02x.%x\n",
                1, dev, func);
    }

    return CMD_RET_SUCCESS;
}

static int ax_pcie_cmd_init(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    return ax_pcie_do_init(argc, argv, AX_PCIE_MODE_RC);
}

static int ax_pcie_ep_cmd_init(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    return ax_pcie_do_init(argc, argv, AX_PCIE_MODE_EP);
}

/*
 * ax_pcie link <port>
 */
static int ax_pcie_cmd_link(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int ret;
    u8 bus, dev, func;
    unsigned int port;
    char *endp;

    if (argc < 3)
        return CMD_RET_USAGE;

    port = simple_strtol(argv[1], &endp, 16);

    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }

    ret = ax_pcie_init_ep_bars(port, bus, dev, func);
    if (ret) {
        printf("Failed to initialize endpoint BARs: %s (%d)\n", ax_pcie_err_str(ret), ret);
        return ax_cmd_ret(ret);
    }

    ax_pcie_print_header(port, bus, dev, func);

    return CMD_RET_SUCCESS;
}

static int ax_pcie_cmd_cfg_read(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port;
    u8 bus, dev, func;
    u16 offset;
    u32 val;
    int ret;

    if (argc != 4)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);

    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }

    offset = simple_strtoul(argv[3], NULL, 0);

    ret = ax_pcie_cfg_read(port, bus, dev, func, offset, &val);
    if (ret) {
        printf("PCIe%d cfg_read %02x.%x.%x offset 0x%04x failed: %s (%d)\n",
                port, bus, dev, func, offset, ax_pcie_err_str(ret), ret);
        return ax_cmd_ret(ret);
    }

    printf("PCIe%d %02x.%x.%x [0x%04x] = 0x%08x\n",
            port, bus, dev, func, offset, val);

    return CMD_RET_SUCCESS;
}

static int ax_pcie_cmd_cfg_write(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port;
    u8 bus, dev, func;
    u16 offset;
    u32 val;
    int ret;

    if (argc != 5)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);

    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }

    offset = simple_strtoul(argv[3], NULL, 0);
    val = simple_strtoul(argv[4], NULL, 0);

    ret = ax_pcie_cfg_write(port, bus, dev, func, offset, val);
    if (ret) {
        printf("PCIe%d cfg_write %02x.%x.%x offset 0x%04x failed: %s (%d)\n",
                port, bus, dev, func, offset, ax_pcie_err_str(ret), ret);
        return ax_cmd_ret(ret);
    }

    printf("PCIe%d %02x.%x.%x [0x%04x] <= 0x%08x\n",
            port, bus, dev, func, offset, val);

    return CMD_RET_SUCCESS;
}

static int ax_pcie_cmd_mem_read(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    u8 port;
    u64 offset;
    size_t len;
    void *buf;
    int ret;

    if (argc != 4)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);
    offset = simple_strtoull(argv[2], NULL, 0);
    len = simple_strtoul(argv[3], NULL, 0);

    if (len == 0) {
        printf("Invalid length: 0\n");
        return CMD_RET_USAGE;
    }

    buf = malloc(len);
    if (!buf) {
        printf("Failed to allocate %zu bytes\n", len);
        return CMD_RET_FAILURE;
    }

    memset(buf, 0, len);

    ret = ax_pcie_mem_read(port, offset, buf, len);
    if (ret) {
        printf("PCIe%d mem_read offset 0x%llx len 0x%zx failed: %s (%d)\n",
                port, offset, len, ax_pcie_err_str(ret), ret);
        free(buf);
        return ax_cmd_ret(ret);
    }

    printf("PCIe%d MEM[0x%llx] len 0x%zx:\n",
            port, offset, len);

    print_buffer((ulong)offset, buf, 1, len, 16);

    free(buf);

    return CMD_RET_SUCCESS;
}

static int ax_pcie_cmd_mem_write(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    u8 port;
    u64 offset;
    u64 value;
    size_t len = sizeof(u32);
    void *buf;
    int ret;

    if (argc != 4 && argc != 5)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);
    offset = simple_strtoull(argv[2], NULL, 0);
    value = simple_strtoull(argv[3], NULL, 0);

    if (argc == 5)
        len = simple_strtoul(argv[4], NULL, 0);

    if (len == 0 || len > sizeof(value)) {
        printf("Invalid length: %zu (valid range: 1-%zu)\n",
                len, sizeof(value));
        return CMD_RET_USAGE;
    }

    buf = calloc(1, len);
    if (!buf) {
        printf("Failed to allocate %zu bytes\n", len);
        return CMD_RET_FAILURE;
    }

    memcpy(buf, &value, len);

    ret = ax_pcie_mem_write(port, offset, buf, len);
    if (ret) {
        printf("PCIe%d mem_write offset 0x%llx len 0x%zx "
                "value 0x%llx failed: %s (%d)\n",
                port, offset, len, value, ax_pcie_err_str(ret), ret);
        free(buf);
        return ax_cmd_ret(ret);
    }

    printf("PCIe%d MEM[0x%llx] <= 0x%0*llx (%zu bytes)\n",
            port, offset,
            (int)(len * 2), value, len);

    free(buf);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie header <port> <bus>.<dev>.<func>
 */
static int ax_pcie_cmd_header(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port;
    u8 bus, dev, func;
    int ret;

    if (argc != 3)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);

    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }

    ax_pcie_print_header(port, bus, dev, func);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie cap <port> <bus>.<dev>.<func>
 */
static int ax_pcie_cmd_cap(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port;
    u8 bus, dev, func;
    int ret;

    if (argc != 3)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);

    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }

    ax_pcie_print_capabilities(port, bus, dev, func);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie debug [-v|-vv] <port> <bus>.<dev>.<num>
 */
static int ax_pcie_cmd_debug(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port, verbose = 0;
    u8 bus, dev, func;
    int ret;
    int first = 1;

    if (argc < 3 || argc > 4)
        return CMD_RET_USAGE;

    if (argc == 4) {
        if (!strcmp(argv[1], "-v"))
            verbose = 1;
        else if (!strcmp(argv[1], "-vv"))
            verbose = 2;
        else
            return CMD_RET_USAGE;
        first = 2;
    }

    port = simple_strtoul(argv[first], NULL, 0);
    ret = ax_pcie_parse_bdf(argv[first + 1], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[first + 1]);
        return CMD_RET_USAGE;
    }

    ret = ax_pcie_debug_print(port);
    if (ret) {
        printf("PCIe%d debug failed: %s (%d)\n", port, ax_pcie_err_str(ret), ret);
        return ax_cmd_ret(ret);
    }

    if (verbose >= 1)
        ax_pcie_print_header(port, bus, dev, func);
    if (verbose >= 2)
        ax_pcie_print_capabilities(port, bus, dev, func);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie msi [enable|disable|status] <port> <bus>.<dev>.<func>
 */
static int ax_pcie_cmd_msi(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port;
    u8 bus, dev, func;
    int ret;

    if (argc != 4)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[2], NULL, 0);
    ret = ax_pcie_parse_bdf(argv[3], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[3]);
        return CMD_RET_USAGE;
    }

    if (!strncmp(argv[1], "s", 1)) {
        ret = ax_pcie_ep_msi_status(port, bus, dev, func);
        if (ret)
            return ax_cmd_ret(ret);

        return CMD_RET_SUCCESS;
    }

    if (!strncmp(argv[1], "e", 1)) {
        printf("PCIe MSI enable: %02x:%02x.%x\n",
                bus, dev, func);

        ret = ax_pcie_ep_disable_msi(port, bus, dev, func);
        if (ret) {
            printf("Failed to disable MSI: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        printf("MSI disabled before program address and data\n");

        /*
         * Program MSI Message Address/Data.
         */
        msi.handler = pcie_cli_msi_handle;
        msi.arg = &msi;
        msi.nr_vectors = 16;
        ret = ax_pcie_ep_program_msi(port, bus, dev, func, &msi);
        if (ret) {
            printf("Failed to program MSI: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        /*
         * Enable MSI.
         */
        ret = ax_pcie_ep_enable_msi(port, bus, dev, func);
        if (ret) {
            printf("Failed to enable MSI: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        printf("MSI enable\n");

        return CMD_RET_SUCCESS;
    }

    if (!strncmp(argv[1], "d", 1)) {
        printf("PCIe MSI disable: %02x:%02x.%x\n",
                bus, dev, func);

        ret = ax_pcie_ep_disable_msi(port, bus, dev, func);
        if (ret) {
            printf("Failed to disable MSI: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        printf("MSI disabled\n");

        /* Hand this function's RP vectors back for the next enable */
        ax_pcie_ep_release_msi(port, bus, dev, func);

        return CMD_RET_SUCCESS;
    }

    return CMD_RET_USAGE;
}

/*
 * ax_pcie msix enable <port> <bus>.<dev>.<func>
 */
static int ax_pcie_cmd_msix(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port;
    u8 bus, dev, func;
    int ret;

    if (argc != 4)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[2], NULL, 0);
    ret = ax_pcie_parse_bdf(argv[3], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[3]);
        return CMD_RET_USAGE;
    }

    if (!strncmp(argv[1], "e", 1)) {
        printf("PCIe MSI-X enable: %02x:%02x.%x\n",
                bus, dev, func);

        ret = ax_pcie_ep_enable_msix(port, bus, dev, func);
        if (ret) {
            printf("Failed to enable MSI-X: %s (%d)\n", ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        return CMD_RET_SUCCESS;
    }

    return CMD_RET_USAGE;
}

/*
 * ax_pcie link_check <port> <bus>.<dev>.<func> <gen> <width>
 *
 * Fails unless the negotiated link speed/width of the function is at least
 * the expected one.
 */
static int ax_pcie_cmd_link_check(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port, cap, ret;
    u8 bus, dev, func;
    u32 exp_gen, exp_width, lnksta, gen, width;

    if (argc != 5)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);
    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }
    exp_gen = simple_strtoul(argv[3], NULL, 0);
    exp_width = simple_strtoul(argv[4], NULL, 0);
    if (!exp_gen || !exp_width)
        return CMD_RET_USAGE;

    cap = ax_pcie_find_cap(port, bus, dev, func, 0, PCI_CAP_ID_PCIE);
    if (cap < 0) {
        printf("PCIe%d %02x:%02x.%x: no PCIe capability: %s (%d)\n", port,
                bus, dev, func, ax_pcie_err_str(cap), cap);
        return ax_cmd_ret(cap);
    }

    ret = ax_pcie_cfg_read32(port, bus, dev, func, cap + PCI_EXP_LNKCTL, &lnksta);
    if (ret)
        return ax_cmd_ret(ret);

    lnksta >>= 16;	/* Link Status is the upper half of the LNKCTL dword */
    gen = lnksta & PCI_EXP_LNKSTA_CLS;
    width = (lnksta & PCI_EXP_LNKSTA_NLW) >> PCI_EXP_LNKSTA_NLW_SHIFT;

    printf("PCIe%d %02x:%02x.%x link: Gen%u x%u (expected Gen%u x%u)\n",
            port, bus, dev, func, gen, width, exp_gen, exp_width);

    if (!gen || !width)
        return AX_PCIE_ERR_LINK_DOWN;
    if (gen < exp_gen)
        return AX_PCIE_ERR_LINK_SPEED;
    if (width < exp_width)
        return AX_PCIE_ERR_LINK_WIDTH;

    printf("PCIe%d link check PASSED\n", port);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie retrain <port> [count]
 *
 * Retrains the link from the root port (0.0.0) `count` times (default 1).
 * Fails if the link does not come back, comes back at a lower speed/width
 * than before, or the endpoint (1.0.0) stops answering config reads.
 */
static int ax_pcie_cmd_retrain(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port, ret, cap, i, count = 1;
    u32 gen0, width0, gen, width;
    u16 sta;

    if (argc != 2 && argc != 3)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);
    if (argc == 3)
        count = simple_strtoul(argv[2], NULL, 0);
    if (count < 1)
        return CMD_RET_USAGE;

    cap = ax_pcie_find_cap(port, 0, 0, 0, 0, PCI_CAP_ID_PCIE);
    if (cap <= 0) {
        printf("PCIe%d root port: no PCIe capability\n", port);
        return cap < 0 ? ax_cmd_ret(cap) : AX_PCIE_ERR_CAPABILITY;
    }

    ret = ax_pcie_cfg_read16(port, 0, 0, 0, cap + PCI_EXP_LNKSTA, &sta);
    if (ret)
        return ax_cmd_ret(ret);
    gen0 = sta & PCI_EXP_LNKSTA_SPEED_MASK;
    width0 = (sta & PCI_EXP_LNKSTA_WIDTH_MASK) >> PCI_EXP_LNKSTA_WIDTH_SHIFT;
    if (!gen0 || !width0 || !(sta & PCI_EXP_LNKSTA_DLL_ACTIVE)) {
        printf("PCIe%d link is down, run 'ax_pcie init' first\n", port);
        return AX_PCIE_ERR_LINK_DOWN;
    }

    printf("PCIe%d link before retrain: Gen%u x%u\n", port, gen0, width0);

    for (i = 1; i <= count; i++) {
        if (ctrlc())
            return CMD_RET_FAILURE;

        ret = ax_pcie_retrain_link(port, 0, 0, 0, PCIE_RETRAIN_TIMEOUT_MS,
                                   &gen, &width);
        if (ret) {
            printf("PCIe%d retrain %d/%d FAILED: %s (%d)\n", port, i, count,
                   ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        printf("PCIe%d retrain %d/%d: Gen%u x%u\n", port, i, count, gen, width);

        if (gen < gen0)
            return AX_PCIE_ERR_LINK_SPEED;
        if (width < width0)
            return AX_PCIE_ERR_LINK_WIDTH;

        ret = ax_pcie_wait_device_ready(port, 1, 0, 0,
                                        PCIE_EP_READY_TIMEOUT_MS);
        if (ret) {
            printf("PCIe%d EP not answering after retrain: %s (%d)\n", port,
                   ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }
    }

    printf("PCIe%d retrain PASSED (%d times)\n", port, count);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie aer <port> <bus>.<dev>.<func> [clear]
 *
 * Reports AER uncorrectable/correctable status. Fails if any bit is set.
 */
#define AX_AER_UNCOR_STATUS	0x04
#define AX_AER_COR_STATUS	0x10

struct ax_aer_bit {
    u8 bit;
    const char *name;
};

static const struct ax_aer_bit ax_aer_uncor_bits[] = {
    {  4, "Data Link Protocol Error" },
    {  5, "Surprise Down Error" },
    { 12, "Poisoned TLP Received" },
    { 13, "Flow Control Protocol Error" },
    { 14, "Completion Timeout" },
    { 15, "Completer Abort" },
    { 16, "Unexpected Completion" },
    { 17, "Receiver Overflow" },
    { 18, "Malformed TLP" },
    { 19, "ECRC Error" },
    { 20, "Unsupported Request" },
    { 21, "ACS Violation" },
    { 22, "Uncorrectable Internal Error" },
    { 23, "MC Blocked TLP" },
    { 24, "AtomicOp Egress Blocked" },
    { 25, "TLP Prefix Blocked" },
    { 26, "Poisoned TLP Egress Blocked" },
};

static const struct ax_aer_bit ax_aer_cor_bits[] = {
    {  0, "Receiver Error" },
    {  6, "Bad TLP" },
    {  7, "Bad DLLP" },
    {  8, "Replay Num Rollover" },
    {  9, "Replay Timer Timeout" },
    { 10, "Advisory Non-Fatal Error" },
    { 11, "Corrected Internal Error" },
    { 12, "Header Log Overflow" },
};

/* Print one line per set status bit, with mask/severity state */
static void ax_aer_decode(const struct ax_aer_bit *tbl, int n, u32 status,
        u32 mask, u32 severity, bool has_sev)
{
    u32 known = 0;
    int i;

    for (i = 0; i < n; i++) {
        u32 b = BIT(tbl[i].bit);

        known |= b;
        if (!(status & b))
            continue;
        printf("    bit %2u  %-30s %s%s\n", tbl[i].bit, tbl[i].name,
                has_sev ? ((severity & b) ? "FATAL" : "NON-FATAL") : "",
                (mask & b) ? (has_sev ? ", masked" : "masked") : "");
    }
    if (status & ~known)
        printf("    unknown bits 0x%08x\n", status & ~known);
}

static int ax_pcie_cmd_aer(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port, cap, ret;
    u8 bus, dev, func;
    u32 uncor, cor;
    bool clear = false;

    if (argc != 3 && argc != 4)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);
    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }
    if (argc == 4) {
        if (strcmp(argv[3], "clear"))
            return CMD_RET_USAGE;
        clear = true;
    }

    cap = ax_pcie_find_cap(port, bus, dev, func, 1, PCI_EXT_CAP_ID_AER);
    if (cap < 0) {
        printf("PCIe%d %02x:%02x.%x: no AER capability: %s (%d)\n", port,
                bus, dev, func, ax_pcie_err_str(cap), cap);
        return ax_cmd_ret(cap);
    }

    ret = ax_pcie_cfg_read32(port, bus, dev, func, cap + AX_AER_UNCOR_STATUS, &uncor);
    if (!ret)
        ret = ax_pcie_cfg_read32(port, bus, dev, func, cap + AX_AER_COR_STATUS, &cor);
    if (ret)
        return ax_cmd_ret(ret);

    printf("PCIe%d %02x:%02x.%x AER (cap @0x%03x): uncorrectable 0x%08x, correctable 0x%08x\n",
            port, bus, dev, func, cap, uncor, cor);

    {
        u32 umask = 0, usev = 0, cmask = 0, ctl = 0, hdr[4] = { 0 };
        int i, pcie_cap;
        u16 devsta = 0;

        ax_pcie_cfg_read32(port, bus, dev, func, cap + PCI_AER_UNCORR_MASK, &umask);
        ax_pcie_cfg_read32(port, bus, dev, func, cap + PCI_AER_UNCORR_SEVERITY, &usev);
        ax_pcie_cfg_read32(port, bus, dev, func, cap + PCI_AER_CORR_MASK, &cmask);
        ax_pcie_cfg_read32(port, bus, dev, func, cap + PCI_AER_CAP_CONTROL, &ctl);

        printf("  uncorrectable mask 0x%08x, severity 0x%08x\n", umask, usev);
        printf("  correctable   mask 0x%08x\n", cmask);
        printf("  capability/control 0x%08x (first error pointer %u, ECRC gen %s/%s, chk %s/%s)\n",
                ctl, ctl & 0x1f,
                (ctl & BIT(5)) ? "cap" : "-", (ctl & BIT(6)) ? "on" : "off",
                (ctl & BIT(7)) ? "cap" : "-", (ctl & BIT(8)) ? "on" : "off");

        if (uncor) {
            printf("  uncorrectable errors:\n");
            ax_aer_decode(ax_aer_uncor_bits, ARRAY_SIZE(ax_aer_uncor_bits),
                    uncor, umask, usev, true);
            for (i = 0; i < 4; i++)
                ax_pcie_cfg_read32(port, bus, dev, func,
                        cap + PCI_AER_HEADER_LOG + 4 * i, &hdr[i]);
            printf("  header log: %08x %08x %08x %08x\n",
                    hdr[0], hdr[1], hdr[2], hdr[3]);
        }
        if (cor) {
            printf("  correctable errors:\n");
            ax_aer_decode(ax_aer_cor_bits, ARRAY_SIZE(ax_aer_cor_bits),
                    cor, cmask, 0, false);
        }

        pcie_cap = ax_pcie_find_cap(port, bus, dev, func, 0, PCI_CAP_ID_PCIE);
        if (pcie_cap > 0 &&
            !ax_pcie_cfg_read16(port, bus, dev, func, pcie_cap + PCI_EXP_DEVSTA, &devsta))
            printf("  device status 0x%04x:%s%s%s%s%s\n", devsta,
                    (devsta & PCI_EXP_DEVSTA_CED) ? " CorrErr" : "",
                    (devsta & PCI_EXP_DEVSTA_NFED) ? " NonFatalErr" : "",
                    (devsta & PCI_EXP_DEVSTA_FED) ? " FatalErr" : "",
                    (devsta & PCI_EXP_DEVSTA_URD) ? " UnsupReq" : "",
                    (devsta & 0xf) ? "" : " none");

        /* Root Error Status exists only on root ports / event collectors */
        if (pcie_cap > 0) {
            u16 pcie_flags = 0;

            ax_pcie_cfg_read16(port, bus, dev, func, pcie_cap + PCI_EXP_CAP, &pcie_flags);
            if (((pcie_flags & PCI_EXP_CAP_TYPE_MASK) >> PCI_EXP_CAP_TYPE_SHIFT) ==
                PCI_EXP_TYPE_ROOT_PORT) {
                u32 rst = 0, src = 0;

                ax_pcie_cfg_read32(port, bus, dev, func, cap + PCI_AER_ROOT_ERR_STATUS, &rst);
                ax_pcie_cfg_read32(port, bus, dev, func, cap + PCI_AER_ROOT_ERR_SRC, &src);
                printf("  root error status 0x%08x:%s%s%s%s, source ID cor %02x:%02x.%x fatal/nonfatal %02x:%02x.%x\n",
                        rst,
                        (rst & BIT(0)) ? " ERR_COR" : "",
                        (rst & BIT(1)) ? " multi-ERR_COR" : "",
                        (rst & BIT(2)) ? " ERR_FATAL/NONFATAL" : "",
                        (rst & BIT(3)) ? " multi-ERR_FATAL/NONFATAL" : "",
                        (src & 0xffff) >> 8, ((src & 0xffff) >> 3) & 0x1f, src & 7,
                        src >> 24, (src >> 19) & 0x1f, (src >> 16) & 7);
                if (clear)
                    ax_pcie_cfg_write(port, bus, dev, func,
                            cap + PCI_AER_ROOT_ERR_STATUS, rst);
            }
        }
    }

    if (clear) {
        ax_pcie_cfg_write(port, bus, dev, func, cap + AX_AER_UNCOR_STATUS, uncor);
        ax_pcie_cfg_write(port, bus, dev, func, cap + AX_AER_COR_STATUS, cor);
    }

    if (uncor || cor) {
        printf("PCIe%d AER errors present%s\n", port, clear ? " (cleared)" : "");
        return AX_PCIE_ERR_AER;
    }

    printf("PCIe%d AER clean\n", port);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie id_check <port> <bus>.<dev>.<func> <vendor> <device> [class]
 *
 * class is the 24-bit class code (base/sub/prog-if).
 */
static int ax_pcie_cmd_id_check(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int port, ret;
    u8 bus, dev, func;
    u32 id, cls, exp_vid, exp_did;

    if (argc != 5 && argc != 6)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);
    ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
    if (ret) {
        printf("Invalid BDF: %s\n", argv[2]);
        return CMD_RET_USAGE;
    }
    exp_vid = simple_strtoul(argv[3], NULL, 16);
    exp_did = simple_strtoul(argv[4], NULL, 16);

    ret = ax_pcie_cfg_read32(port, bus, dev, func, PCI_CFG_VENDOR_ID, &id);
    if (ret)
        return ax_cmd_ret(ret);

    printf("PCIe%d %02x:%02x.%x ID %04x:%04x (expected %04x:%04x)\n", port,
            bus, dev, func, id & 0xffff, id >> 16, exp_vid, exp_did);

    if ((id & 0xffff) != exp_vid)
        return AX_PCIE_ERR_VENDOR_ID;
    if ((id >> 16) != exp_did)
        return AX_PCIE_ERR_DEVICE_ID;

    if (argc == 6) {
        ret = ax_pcie_cfg_read32(port, bus, dev, func, 0x08, &cls);
        if (ret)
            return ax_cmd_ret(ret);
        cls >>= 8;
        printf("  class %06x (expected %06lx)\n", cls,
                simple_strtoul(argv[5], NULL, 16));
        if (cls != simple_strtoul(argv[5], NULL, 16))
            return AX_PCIE_ERR_CLASS_CODE;
    }

    printf("PCIe%d ID check PASSED\n", port);

    return CMD_RET_SUCCESS;
}

/*
 * ---------------------------------------------------------------------------
 * EP BAR read/write test
 * ---------------------------------------------------------------------------
 *
 * Every memory BAR of every endpoint function is accessed from the root
 * port through the outbound window.  On the EP side each BAR is translated
 * (inbound ATU) to its own DDR buffer, so:
 *
 *  1. Data bus test   - walking 1/0 and 0x55/0xAA patterns on word 0,
 *                       catches stuck / shorted data bits.
 *  2. Byte lane test  - byte writes, 32-bit read back,
 *                       catches broken byte enables.
 *  3. Address test    - fill ALL BARs of ALL functions with an address
 *                       unique pattern, then verify all of them (and again
 *                       with the inverted pattern).  Because every BAR is
 *                       written before any is checked, two BARs/functions
 *                       translated to the same DDR, or a wrong/short
 *                       inbound window, show up as mismatches.
 *
 * The test is destructive for the EP DDR behind the BARs.
 */

#define AX_PCIE_BT_MAX_BARS	64
#define AX_PCIE_BT_CHUNK	SZ_4K
#define AX_PCIE_BT_MAX_ERRS	8
#define AX_PCIE_BT_NBARS	6

struct ax_pcie_bt_bar {
    u8 bus;
    u8 dev;
    u8 func;
    u8 index;
    bool is_64bit;
    bool prefetch;
    bool rom;	/* Expansion ROM (RAM-backed on the EP, tested like a BAR) */
    bool vf;	/* SR-IOV VF BAR: one window covering all VFs of the PF */
    u64 addr;	/* PCI bus address programmed in the BAR */
    u64 size;	/* BAR size */
    u64 len;	/* bytes under test */
    u64 off;	/* offset for ax_pcie_mem_read/write */
    u32 tag;	/* per-BAR pattern salt */
    u32 errors;
};

static struct ax_pcie_bt_bar ax_pcie_bt_bars[AX_PCIE_BT_MAX_BARS];

/*
 * Convert a PCI bus address into the offset ax_pcie_mem_read/write expect
 * (relative to the first outbound region's CPU address).
 */
static int ax_pcie_bt_bus_to_off(u8 port, u64 bus_addr, u64 len, u64 *off)
{
    struct ax_pci_region *regions;
    int cnt, i, ret;
    u64 phys0;

    ret = ax_pcie_get_regions(port, &regions, &cnt);
    if (ret)
        return ret;

    if (!cnt)
        return -AX_PCIE_ERR_BAR_ACCESS;

    phys0 = (u64)regions[0].phys_start;

    for (i = 0; i < cnt; i++) {
        u64 base = (u64)regions[i].bus_start;
        u64 size = regions[i].size;

        if (!size || bus_addr < base || bus_addr - base + len > size)
            continue;

        *off = (bus_addr - base) + ((u64)regions[i].phys_start - phys0);
        return 0;
    }

    return -AX_PCIE_ERR_BAR_ACCESS;
}

static inline u32 ax_pcie_bt_pattern(const struct ax_pcie_bt_bar *b,
        u64 off, u32 seed)
{
    u64 a = b->addr + off;

    return ((u32)a ^ (u32)(a >> 32) ^ b->tag) ^ seed;
}

static void ax_pcie_bt_report(struct ax_pcie_bt_bar *b, const char *test,
        u64 off, u32 exp, u32 got)
{
    if (b->errors++ < AX_PCIE_BT_MAX_ERRS) {
        if (b->rom)
            printf("    [%02x:%02x.%x ROM] %s: bus 0x%llx exp 0x%08x got 0x%08x (xor 0x%08x)\n",
                    b->bus, b->dev, b->func, test,
                    b->addr + off, exp, got, exp ^ got);
        else
            printf("    [%02x:%02x.%x %sBAR%d] %s: bus 0x%llx exp 0x%08x got 0x%08x (xor 0x%08x)\n",
                    b->bus, b->dev, b->func, b->vf ? "VF" : "", b->index, test,
                    b->addr + off, exp, got, exp ^ got);
    }
}

static int ax_pcie_bt_wr32(u8 port, struct ax_pcie_bt_bar *b, u64 off, u32 v)
{
    return ax_pcie_mem_write(port, b->off + off, &v, sizeof(v));
}

static int ax_pcie_bt_rd32(u8 port, struct ax_pcie_bt_bar *b, u64 off, u32 *v)
{
    return ax_pcie_mem_read(port, b->off + off, v, sizeof(*v));
}

/* Walking 1/0 + fixed patterns on the first word of the BAR */
static int ax_pcie_bt_data_bus(u8 port, struct ax_pcie_bt_bar *b)
{
    static const u32 fixed[] = {
        0x00000000, 0xffffffff, 0x55555555, 0xaaaaaaaa,
        0x5a5aa5a5, 0xa5a55a5a, 0x01234567, 0xfedcba98,
    };
    u32 exp, got;
    int i, ret;

    for (i = 0; i < 64 + (int)ARRAY_SIZE(fixed); i++) {
        if (i < 32)
            exp = BIT(i);
        else if (i < 64)
            exp = ~BIT(i - 32);
        else
            exp = fixed[i - 64];

        ret = ax_pcie_bt_wr32(port, b, 0, exp);
        if (!ret)
            ret = ax_pcie_bt_rd32(port, b, 0, &got);
        if (ret)
            return ret;

        if (got != exp)
            ax_pcie_bt_report(b, "data-bus", 0, exp, got);
    }

    return 0;
}

/* Byte writes on the last word under test, 32-bit read back */
static int ax_pcie_bt_byte_lane(u8 port, struct ax_pcie_bt_bar *b)
{
    u64 off = b->len - sizeof(u32);
    u32 exp = 0, got;
    u8 v;
    int i, ret;

    ret = ax_pcie_bt_wr32(port, b, off, 0);
    if (ret)
        return ret;

    for (i = 0; i < 4; i++) {
        v = 0x11 * (i + 1) ^ b->tag;
        ret = ax_pcie_mem_write(port, b->off + off + i, &v, 1);
        if (ret)
            return ret;

        exp |= (u32)v << (i * 8);

        ret = ax_pcie_bt_rd32(port, b, off, &got);
        if (ret)
            return ret;

        if (got != exp)
            ax_pcie_bt_report(b, "byte-lane", off, exp, got);
    }

    return 0;
}

static int ax_pcie_bt_fill(u8 port, struct ax_pcie_bt_bar *b, u32 seed,
        u32 *buf)
{
    u64 pos, n, i;
    int ret;

    for (pos = 0; pos < b->len; pos += n) {
        n = min_t(u64, AX_PCIE_BT_CHUNK, b->len - pos);

        for (i = 0; i < n / 4; i++)
            buf[i] = ax_pcie_bt_pattern(b, pos + i * 4, seed);

        ret = ax_pcie_mem_write(port, b->off + pos, buf, n);
        if (ret)
            return ret;

        if (ctrlc())
            return -EINTR;
    }

    return 0;
}

static int ax_pcie_bt_verify(u8 port, struct ax_pcie_bt_bar *b, u32 seed,
        u32 *buf)
{
    u64 pos, n, i;
    u32 exp;
    int ret;

    for (pos = 0; pos < b->len; pos += n) {
        n = min_t(u64, AX_PCIE_BT_CHUNK, b->len - pos);

        ret = ax_pcie_mem_read(port, b->off + pos, buf, n);
        if (ret)
            return ret;

        for (i = 0; i < n / 4; i++) {
            exp = ax_pcie_bt_pattern(b, pos + i * 4, seed);
            if (buf[i] != exp)
                ax_pcie_bt_report(b, seed ? "address~" : "address",
                        pos + i * 4, exp, buf[i]);
        }

        if (ctrlc())
            return -EINTR;
    }

    return 0;
}

/*
 * Collect the Expansion ROM of one function.  Returns 1 if added, 0 if
 * skipped, or a negative errno.
 */
static int ax_pcie_bt_collect_rom(u8 port, u8 bus, u8 dev, u8 func,
        u64 max_len, struct ax_pcie_bt_bar *tbl, int used)
{
    struct ax_pcie_exp_rom rom;
    struct ax_pcie_bt_bar *b;
    int ret;

    ret = ax_pcie_get_exp_rom(port, bus, dev, func, &rom);
    if (ret) {
        if (ret == -AX_PCIE_ERR_BAR_TYPE)
            return 0;
        printf("  %02x:%02x.%x ROM: read failed: %s (%d)\n",
                bus, dev, func, ax_pcie_err_str(ret), ret);
        return ret;
    }

    if (!rom.size)
        return 0;

    if (!rom.addr || !rom.enabled) {
        printf("  %02x:%02x.%x ROM: size 0x%x not %s, skipped\n",
                bus, dev, func, rom.size,
                rom.addr ? "enabled" : "assigned");
        return 0;
    }

    if (used >= AX_PCIE_BT_MAX_BARS) {
        printf("  too many BARs, max %d\n", AX_PCIE_BT_MAX_BARS);
        return -AX_PCIE_ERR_BAR_ASSIGN;
    }

    b = &tbl[used];
    memset(b, 0, sizeof(*b));
    b->bus = bus;
    b->dev = dev;
    b->func = func;
    b->index = 6;
    b->rom = true;
    b->addr = rom.addr;
    b->size = rom.size;
    b->len = (max_len && max_len < rom.size) ? max_len : rom.size;
    b->len &= ~(u64)3;

    if (b->len < sizeof(u32))
        return 0;

    if (ax_pcie_bt_bus_to_off(port, b->addr, b->len, &b->off)) {
        printf("  %02x:%02x.%x ROM: bus 0x%llx+0x%llx outside outbound window, skipped\n",
                bus, dev, func, b->addr, b->len);
        return 0;
    }

    printf("  %02x:%02x.%x ROM : bus 0x%010llx size 0x%llx, testing 0x%llx bytes\n",
            bus, dev, func, b->addr, b->size, b->len);

    return 1;
}

/*
 * Collect the memory BARs of one function, or with @vf the SR-IOV VF BARs
 * of a PF.  Returns the number of entries added, or a negative errno.
 */
static int ax_pcie_bt_collect_bars(u8 port, u8 bus, u8 dev, u8 func,
        u64 max_len, struct ax_pcie_bt_bar *tbl, int used, bool vf)
{
    struct ax_pcie_bar bar;
    struct ax_pcie_bt_bar *b;
    const char *pfx = vf ? "VF " : "";
    int added = 0;
    int i, j, ret;

    for (i = 0; i < AX_PCIE_BT_NBARS; i += ret) {
        ret = vf ? ax_pcie_get_vf_bar(port, bus, dev, func, i, &bar) :
                ax_pcie_get_ep_bar(port, bus, dev, func, i, &bar);
        if (ret < 0) {
            if (ret == -AX_PCIE_ERR_INVALID_PARAM && i > 0)	/* bridge: only 2 BARs */
                break;
            printf("  %02x:%02x.%x %sBAR%d: read failed: %s (%d)\n",
                    bus, dev, func, pfx, i, ax_pcie_err_str(ret), ret);
            return ret;
        }

        if (!bar.size || bar.is_io)
            continue;

        if (!bar.addr) {
            printf("  %02x:%02x.%x %sBAR%d: size 0x%llx not assigned, skipped\n",
                    bus, dev, func, pfx, i, bar.size);
            continue;
        }

        /* Same window already listed (e.g. ECAM aliasing of dev numbers) */
        for (j = 0; j < used + added; j++)
            if (tbl[j].addr == bar.addr && tbl[j].size == bar.size)
                break;
        if (j < used + added) {
            printf("  %02x:%02x.%x %sBAR%d: same window as %02x:%02x.%x BAR%d, skipped\n",
                    bus, dev, func, pfx, i, tbl[j].bus, tbl[j].dev,
                    tbl[j].func, tbl[j].index);
            continue;
        }

        if (used + added >= AX_PCIE_BT_MAX_BARS) {
            printf("  too many BARs, max %d\n", AX_PCIE_BT_MAX_BARS);
            return -AX_PCIE_ERR_BAR_ASSIGN;
        }

        b = &tbl[used + added];
        memset(b, 0, sizeof(*b));
        b->bus = bus;
        b->dev = dev;
        b->func = func;
        b->index = i;
        b->vf = vf;
        b->is_64bit = bar.is_64bit;
        b->prefetch = bar.prefetch;
        b->addr = bar.addr;
        b->size = bar.size;
        b->len = (max_len && max_len < bar.size) ? max_len : bar.size;
        b->len &= ~(u64)3;
        b->tag = ((bus << 16) | (dev << 11) | (func << 8) | (vf ? i + 8 : i)) *
                0x9e3779b9;

        if (b->len < sizeof(u32)) {
            printf("  %02x:%02x.%x %sBAR%d: too small, skipped\n",
                    bus, dev, func, pfx, i);
            continue;
        }

        if (ax_pcie_bt_bus_to_off(port, b->addr, b->len, &b->off)) {
            printf("  %02x:%02x.%x %sBAR%d: bus 0x%llx+0x%llx outside outbound window, skipped\n",
                    bus, dev, func, pfx, i, b->addr, b->len);
            continue;
        }

        printf("  %02x:%02x.%x %sBAR%d: bus 0x%010llx size 0x%llx %s%s, testing 0x%llx bytes\n",
                bus, dev, func, pfx, i, b->addr, b->size,
                b->is_64bit ? "64-bit" : "32-bit",
                b->prefetch ? " pref" : "", b->len);
        added++;
    }

    return added;
}

/*
 * Collect every testable window of one function: memory BARs, SR-IOV VF
 * BARs (assigned and enabled here) and the Expansion ROM.  Returns the
 * number of entries added, or a negative errno.
 */
static int ax_pcie_bt_collect(u8 port, u8 bus, u8 dev, u8 func,
        u64 max_len, struct ax_pcie_bt_bar *tbl, int used)
{
    u16 command;
    int added, ret;

    ret = ax_pcie_cfg_read16(port, bus, dev, func, PCI_CFG_COMMAND, &command);
    if (ret)
        return ret;

    if (!(command & PCI_COMMAND_MEMORY))
        printf("  %02x:%02x.%x: Memory Space disabled, run 'ax_pcie init' first\n",
                bus, dev, func);

    added = ax_pcie_bt_collect_bars(port, bus, dev, func, max_len, tbl,
            used, false);
    if (added < 0)
        return added;

    ret = ax_pcie_init_vf_bars(port, bus, dev, func);
    if (ret < 0) {
        printf("  %02x:%02x.%x SR-IOV: VF BAR setup failed: %s (%d)\n",
                bus, dev, func, ax_pcie_err_str(ret), ret);
        return ret;
    }
    if (ret) {
        printf("  %02x:%02x.%x SR-IOV: %d VF(s)\n", bus, dev, func, ret);
        ret = ax_pcie_bt_collect_bars(port, bus, dev, func, max_len, tbl,
                used + added, true);
        if (ret < 0)
            return ret;
        added += ret;
    }

    ret = ax_pcie_bt_collect_rom(port, bus, dev, func, max_len, tbl,
            used + added);
    if (ret < 0)
        return ret;

    return added + ret;
}

/*
 * ax_pcie bar_test <port> [<bus>.<dev>.<func>] [len]
 */
static int ax_pcie_cmd_bar_test(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    struct ax_pcie_bt_bar *tbl = ax_pcie_bt_bars;
    u8 port, bus = 1, dev, func;
    u8 dev_lo = 0, dev_hi = PCI_MAX_PCI_DEVICES - 1;
    u8 func_lo = 0, func_hi = PCI_MAX_PCI_FUNCTIONS - 1;
    u64 max_len = 0;
    u32 id, total_err = 0;
    u32 *buf;
    int nfunc = 0, n = 0;
    int i, ret;

    if (argc < 2 || argc > 4)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 0);

    if (argc >= 3 && strcmp(argv[2], "all")) {
        ret = ax_pcie_parse_bdf(argv[2], &bus, &dev, &func);
        if (ret) {
            printf("Invalid BDF: %s\n", argv[2]);
            return CMD_RET_USAGE;
        }
        dev_lo = dev_hi = dev;
        func_lo = func_hi = func;
    }

    if (argc == 4)
        max_len = simple_strtoull(argv[3], NULL, 0);

    printf("PCIe%d BAR test, scanning bus %02x\n", port, bus);

    for (dev = dev_lo; dev <= dev_hi; dev++) {
        for (func = func_lo; func <= func_hi; func++) {
            ret = ax_pcie_cfg_read32(port, bus, dev, func,
                    PCI_CFG_VENDOR_ID, &id);
            if (ret || (id & 0xffff) == 0xffff || (id & 0xffff) == 0)
                continue;

            printf("  %02x:%02x.%x [%04x:%04x]\n",
                    bus, dev, func, id & 0xffff, id >> 16);
            nfunc++;

            ret = ax_pcie_bt_collect(port, bus, dev, func, max_len, tbl, n);
            if (ret < 0)
                return ax_cmd_ret(ret);
            n += ret;
        }
    }

    if (!nfunc) {
        printf("No function found on bus %02x\n", bus);
        return CMD_RET_FAILURE;
    }

    if (!n) {
        printf("No memory BAR to test\n");
        return CMD_RET_FAILURE;
    }

    buf = malloc(AX_PCIE_BT_CHUNK);
    if (!buf)
        return CMD_RET_FAILURE;

    /* 1/2: per-BAR data bus and byte lane */
    printf("\n[1/3] Data bus test\n");
    for (i = 0; i < n; i++) {
        ret = ax_pcie_bt_data_bus(port, &tbl[i]);
        if (ret)
            goto out;
    }

    printf("[2/3] Byte lane test\n");
    for (i = 0; i < n; i++) {
        ret = ax_pcie_bt_byte_lane(port, &tbl[i]);
        if (ret)
            goto out;
    }

    /* 3: fill everything, then verify everything; true then inverted */
    printf("[3/3] Address test (%d BARs, %d functions)\n", n, nfunc);
    for (u32 seed = 0; ; seed = ~0U) {
        for (i = 0; i < n; i++) {
            ret = ax_pcie_bt_fill(port, &tbl[i], seed, buf);
            if (ret)
                goto out;
        }

        for (i = 0; i < n; i++) {
            ret = ax_pcie_bt_verify(port, &tbl[i], seed, buf);
            if (ret)
                goto out;
        }

        if (seed)
            break;
    }

    ret = 0;

out:
    free(buf);

    if (ret == -EINTR) {
        printf("\nInterrupted\n");
        return CMD_RET_FAILURE;
    }

    if (ret)
        printf("\nPCIe access failed: %s (%d)\n", ax_pcie_err_str(ret), ret);

    printf("\n  BDF      BAR   Bus address         Size        Result\n");
    for (i = 0; i < n; i++) {
        char name[6];

        if (tbl[i].rom)
            snprintf(name, sizeof(name), "ROM");
        else
            snprintf(name, sizeof(name), tbl[i].vf ? "VF%d" : "%d", tbl[i].index);

        printf("  %02x:%02x.%x  %-4s  0x%016llx  0x%08llx  ",
                tbl[i].bus, tbl[i].dev, tbl[i].func, name,
                tbl[i].addr, tbl[i].size);
        if (tbl[i].errors)
            printf("FAIL (%u errors)\n", tbl[i].errors);
        else
            printf("PASS\n");
        total_err += tbl[i].errors;
    }

    if (ret || total_err) {
        printf("PCIe%d BAR test FAILED\n", port);
        return ret ? ax_cmd_ret(ret) : AX_PCIE_ERR_DATA_MISMATCH;
    }

    printf("PCIe%d BAR test PASSED\n", port);

    return CMD_RET_SUCCESS;
}

/*
 * ax_pcie msi <port> <speed>
 */
static int ax_pcie_cmd_trigger_msi(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    int ret;
    unsigned int port;
    unsigned int pf_num;
    uint msi_id;
    char *endp;

    if (argc != 4)
        return CMD_RET_USAGE;

    port = simple_strtol(argv[1], &endp, 16);
    pf_num = simple_strtol(argv[2], &endp, 16);
    msi_id = simple_strtol(argv[3], &endp, 16);

    ret = ax_pcie_set_msi(port, pf_num, msi_id);
    if (ret)
        return ax_cmd_ret(ret);

    printf("PCIe_EP_x%d Func: %d send MSI successed\n", port, pf_num);

    return CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_pcie,
        "init <port> <speed>\n"
        " - Initialize PCIe controller\n"
        "\n"
        "link <port> <bus>.<dev>.<func>\n"
        " - Program the BARs of one function and print its header\n"
        "   (link training is done by init)\n"
        "\n"
        "link_check <port> <bus>.<dev>.<func> <gen> <width>\n"
        " - Fail if negotiated link speed/width is below expected\n"
        "\n"
        "retrain <port> [count]\n"
        " - Retrain the link from the root port count times (default 1);\n"
        "   fails if the link drops, degrades or the EP stops answering\n"
        "\n"
        "aer <port> <bus>.<dev>.<func> [clear]\n"
        " - Show AER status; fails if any error bit set\n"
        "\n"
        "id_check <port> <bus>.<dev>.<func> <vid> <did> [class]\n"
        " - Fail if vendor/device ID (hex) or class code differ\n"
        "\n"
        "header <port> <bus>.<dev>.<func>\n"
        " - Print PCI configuration header\n"
        "\n"
        "cap <port> <bus>.<dev>.<func>\n"
" - Print PCI capabilities\n"
"\n"
"cfg_read <port> <bus>.<dev>.<func> <offset>\n"
" - Read PCIe configuration space\n"
"\n"
"cfg_write <port> <bus>.<dev>.<func> <offset> <value>\n"
" - Write PCIe configuration space\n"
"\n"
"mem_read <port> <addr> <len>\n"
" - Read PCIe memory\n"
"\n"
"mem_write <port> <addr> <value> <len>\n"
" - Write PCIe memory\n"
"\n"
"bar_test <port> [<bus>.<dev>.<func>|all] [len]\n"
" - R/W test all memory BARs, SR-IOV VF BARs (assigned and enabled\n"
"   here) and ROM of all EP functions (default bus 1, all dev/func).\n"
"   len: bytes per BAR (default whole BAR). Destructive.\n"
"\n"
"msi <enable|disable|status> <port> <bus>.<dev>.<func>\n"
" - Config EP MSI\n"
"\n"
"msix enable <port> <bus>.<dev>.<func>\n"
" - Enable EP MSI-X\n"
"\n"
"debug [-v|-vv] <port> <bus>.<dev>.<func>\n"
" - Print PCIe config (-v header, -vv header + capabilities)"
);

U_BOOT_CMD_WITH_SUBCMDS(ax_pcie, "Axiado bare-metal PCIe diagnostics test", ax_pcie_help_text,
        U_BOOT_SUBCMD_MKENT(init, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_init),
        U_BOOT_SUBCMD_MKENT(link, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_link),
        U_BOOT_SUBCMD_MKENT(header, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_header),
        U_BOOT_SUBCMD_MKENT(cap, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_cap),
        U_BOOT_SUBCMD_MKENT(cfg_read, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_cfg_read),
        U_BOOT_SUBCMD_MKENT(cfg_write, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_cfg_write),
        U_BOOT_SUBCMD_MKENT(mem_read, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_mem_read),
        U_BOOT_SUBCMD_MKENT(mem_write, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_mem_write),
        U_BOOT_SUBCMD_MKENT(link_check, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_link_check),
        U_BOOT_SUBCMD_MKENT(retrain, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_retrain),
        U_BOOT_SUBCMD_MKENT(aer, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_aer),
        U_BOOT_SUBCMD_MKENT(id_check, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_id_check),
        U_BOOT_SUBCMD_MKENT(bar_test, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_bar_test),
        U_BOOT_SUBCMD_MKENT(msi, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_msi),
        U_BOOT_SUBCMD_MKENT(msix, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_msix),
        U_BOOT_SUBCMD_MKENT(debug, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_debug));

/*
 * In EP mode the x2 port exposes the USB controllers as PF0..PF4 (BAR0 =
 * controller registers, see pcie_x2.func[] in axiado_pcie.c). The host's
 * xHCI driver hands them host addresses for DMA, so the USB SMMU must send
 * that DMA to the PCIe outbound window of the PF.
 */
static const char *const ax_pcie_ep_usb_pf[] = {
        "usb3_0", "usb3_1", "usb2_0", "usb2_1", "usb2_2",
};

#define AX_PCIE_EP_USB_HOST_ADDR    0x0ULL
#define AX_PCIE_EP_USB_WIN_SIZE     SZ_512M

static int ax_pcie_ep_usb_find_smmu(const char *name, struct ax_mmu_client *c)
{
    int i, ret;

    for (i = 0; (ret = ax_mmu_client(i, c)) != -ENOENT; i++) {
        if (ret == -ENOSYS)
            return ret;
        if (!strcmp(c->name, name))
            return ret;
    }

    return -ENOENT;
}

/*
 * ax_pcie_ep usb_dma <port> [host_addr] [size]
 *
 * For each USB PF n: outbound window n (AXI <PCIe memory> + n * size ->
 * host_addr) and USB SMMU context bank n, which maps the controller's
 * StreamID: host_addr .. + size -> that window. DMA to a host address
 * outside the range faults in the SMMU ('ax_mmu fault usb').
 */
static int ax_pcie_ep_cmd_usb_dma(struct cmd_tbl *cmdtp, int flag,
        int argc, char *const argv[])
{
    u64 host = AX_PCIE_EP_USB_HOST_ADDR, size = AX_PCIE_EP_USB_WIN_SIZE;
    struct ax_mmu_client c;
    struct ax_mmu_info info;
    unsigned int port;
    u64 axi;
    int pf, ret;

    if (argc < 2)
        return CMD_RET_USAGE;

    port = simple_strtoul(argv[1], NULL, 16);
    if (argc > 2)
        host = simple_strtoull(argv[2], NULL, 16);
    if (argc > 3)
        size = simple_strtoull(argv[3], NULL, 16);

    if (port != 2) {
        printf("Only PCIe_x2 has the USB functions\n");
        return CMD_RET_USAGE;
    }

    for (pf = 0; pf < ARRAY_SIZE(ax_pcie_ep_usb_pf); pf++) {
        ret = ax_pcie_ep_outbound(port, pf, host, size, &axi);
        if (ret) {
            printf("PF_%d: outbound window failed: %s (%d)\n", pf,
                    ax_pcie_err_str(ret), ret);
            return ax_cmd_ret(ret);
        }

        ret = ax_pcie_ep_usb_find_smmu(ax_pcie_ep_usb_pf[pf], &c);
        if (ret) {
            printf("PF_%d: no SMMU for %s (%d)\n", pf,
                    ax_pcie_ep_usb_pf[pf], ret);
            return ax_cmd_ret(ret);
        }

        /* The SMMU is shared by all USB PFs: bring it up only once */
        ret = ax_mmu_probe(c.smmu, &info);
        if (!ret && !info.initialized)
            ret = ax_mmu_init(c.smmu);
        /* Context bank n belongs to PF n; drop what a previous run mapped */
        if (!ret)
            ret = ax_mmu_unmap_all(c.smmu, pf);
        if (!ret)
            ret = ax_mmu_map(c.smmu, pf, host, axi, size,
                    AX_MMU_PROT_READ | AX_MMU_PROT_WRITE);
        if (!ret)
            ret = ax_mmu_set_stream(c.smmu, pf, c.sid,
                    AX_MMU_STREAM_TRANSLATE);
        if (ret) {
            printf("PF_%d: SMMU %s setup failed (%d)\n", pf,
                    ax_mmu_name(c.smmu), ret);
            return ax_cmd_ret(ret);
        }

        printf("PF_%d %-6s SID %u CB%d: host 0x%010llx -> AXI 0x%010llx "
                "[0x%llx]\n", pf, c.name, c.sid, pf, host, axi, size);
    }

    return CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_pcie_ep,
        "init <port> <speed>\n"
        " - Initialize PCIe as Endpoint\n"
        "msi <port> <func> <msi_id>\n"
        " - Trigger PCIe MSI Interrupt\n"
        "usb_dma <port> [host_addr] [size]\n"
        " - Send the DMA of the USB PFs to the host through the USB SMMU and\n"
        "   one outbound window per PF (hex, default 0 and 0x20000000;\n"
        "   size is a power of two, host_addr aligned to it)\n"
        );

U_BOOT_CMD_WITH_SUBCMDS(ax_pcie_ep, "Axiado bare-metal PCIe Endpoint diagnostics test", ax_pcie_ep_help_text,
        U_BOOT_SUBCMD_MKENT(init, CONFIG_SYS_MAXARGS, 1, ax_pcie_ep_cmd_init),
        U_BOOT_SUBCMD_MKENT(msi, CONFIG_SYS_MAXARGS, 1, ax_pcie_cmd_trigger_msi),
        U_BOOT_SUBCMD_MKENT(usb_dma, CONFIG_SYS_MAXARGS, 1, ax_pcie_ep_cmd_usb_dma));

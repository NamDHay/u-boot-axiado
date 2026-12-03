// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <command.h>
#include <console.h>
#include <dm.h>
#include <vsprintf.h>
#include <linux/ctype.h>
#include <linux/string.h>

#include "ax_cmd_ret.h"
#include "ax_mmu.h"

/* An instance is given by its name or its index in 'ax_mmu list' */
static int ax_mmu_cli_id(const char *arg)
{
    int i, n = ax_mmu_count();

    if (n < 0) {
        printf("SMMU not supported.\n");
        return -1;
    }

    for (i = 0; i < n; i++)
        if (!strcmp(arg, ax_mmu_name(i)))
            return i;

    if (isdigit(arg[0])) {
        i = simple_strtoul(arg, NULL, 10);
        if (i < n)
            return i;
    }

    printf("Unknown SMMU '%s', see 'ax_mmu list'\n", arg);
    return -1;
}

static int ax_mmu_cli_fail(const char *what, int ret)
{
    if (ret == -ENOSYS)
        printf("%s not supported.\n", what);
    else if (ret == -ENXIO)
        printf("%s failed: run 'ax_mmu init' first (%d)\n", what, ret);
    else
        printf("%s failed (%d)\n", what, ret);

    return ax_cmd_ret(ret);
}

static int do_ax_mmu_list(struct cmd_tbl *cmdtp, int flag, int argc,
                          char *const argv[])
{
    struct ax_mmu_info info;
    int i, n = ax_mmu_count();

    if (n < 0)
        return ax_mmu_cli_fail("SMMU", n);

    for (i = 0; i < n; i++) {
        /* An instance without a base cannot be probed */
        if (ax_mmu_probe(i, &info) == -EINVAL) {
            printf("%2d  %-8s (no base, see 'ax_mmu base')\n", i,
                   ax_mmu_name(i));
            continue;
        }
        printf("%2d  %-8s 0x%08llx  IDR0 0x%08x  IDR1 0x%08x%s\n", i,
               info.name, (u64)info.base, info.idr[0], info.idr[1],
               info.initialized ? "  initialized" : "");
    }

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_base(struct cmd_tbl *cmdtp, int flag, int argc,
                          char *const argv[])
{
    int id, ret;

    if (argc < 3)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    ret = ax_mmu_set_base(id, simple_strtoull(argv[2], NULL, 16));
    if (ret)
        return ax_mmu_cli_fail("Setting the base", ret);

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_info(struct cmd_tbl *cmdtp, int flag, int argc,
                          char *const argv[])
{
    struct ax_mmu_info info;
    int id, ret, i;

    if (argc < 2)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    ret = ax_mmu_probe(id, &info);
    if (ret && ret != -ENODEV)
        return ax_mmu_cli_fail("Reading the SMMU", ret);

    printf("SMMU %s at 0x%llx", info.name, (u64)info.base);
    if (info.size)
        printf(", region 0x%lx bytes", info.size);
    printf("\n");
    for (i = 0; i < 8; i++)
        printf("  IDR%d   0x%08x\n", i, info.idr[i]);

    if (ret) {
        printf("  The ID registers do not describe an SMMUv2.\n");
        return ax_cmd_ret(ret);
    }

    printf("  SMMUv%u.%u, stage 1 %s, stage 2 %s, ATOS %s, 4K granule %s, "
           "coherent walk %s\n", info.arch_major, info.arch_minor,
           info.s1ts ? "yes" : "no", info.s2ts ? "yes" : "no",
           info.atos ? "yes" : "no", info.gran4k ? "yes" : "no",
           info.cttw ? "yes" : "no");
    printf("  %u SMR groups, %u context banks, StreamID %u bits\n",
           info.num_smr, info.num_cb, info.sid_bits);
    printf("  Page 0x%x, context banks at +0x%lx; input %u bits, output %u "
           "bits\n", info.page_size, info.cb_offset, info.ubs_bits,
           info.oas_bits);
    printf("  sCR0   0x%08x (SMMU %s, unmatched streams %s)\n", info.cr0,
           info.cr0 & BIT(0) ? "disabled" : "enabled",
           info.cr0 & BIT(10) ? "fault" : "bypass");
    printf("  sGFSR  0x%08x\n", info.gfsr);
    if (info.initialized)
        printf("  Driver: stage 1 input address %u bits\n", info.va_bits);
    else
        printf("  Driver: not initialized\n");

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_init(struct cmd_tbl *cmdtp, int flag, int argc,
                          char *const argv[])
{
    int id, ret;

    if (argc < 2)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    ret = ax_mmu_init(id);
    if (ret)
        return ax_mmu_cli_fail("SMMU init", ret);

    printf("SMMU %s enabled, every stream in bypass\n", ax_mmu_name(id));
    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_deinit(struct cmd_tbl *cmdtp, int flag, int argc,
                            char *const argv[])
{
    int id, ret;

    if (argc < 2)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    ret = ax_mmu_deinit(id);
    if (ret)
        return ax_mmu_cli_fail("SMMU deinit", ret);

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_usf(struct cmd_tbl *cmdtp, int flag, int argc,
                         char *const argv[])
{
    int id, ret;

    if (argc < 3 || (strcmp(argv[2], "fault") && strcmp(argv[2], "bypass")))
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    ret = ax_mmu_set_usf(id, !strcmp(argv[2], "fault"));
    if (ret)
        return ax_mmu_cli_fail("Setting sCR0.USFCFG", ret);

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_clients(struct cmd_tbl *cmdtp, int flag, int argc,
                             char *const argv[])
{
    struct ax_mmu_client c;
    int i, ret;

    for (i = 0; (ret = ax_mmu_client(i, &c)) != -ENOENT; i++) {
        if (ret == -ENOSYS)
            return ax_mmu_cli_fail("SMMU", ret);
        if (ret)
            printf("  %-9s SID %u  (its SMMU is not in 'ax_mmu list')\n",
                   c.name, c.sid);
        else
            printf("  %-9s SID %u  on %s\n", c.name, c.sid,
                   ax_mmu_name(c.smmu));
    }

    return CMD_RET_SUCCESS;
}

/* ax_mmu stream <smmu> <cb> <sid> <mode> */
static int do_ax_mmu_stream(struct cmd_tbl *cmdtp, int flag, int argc,
                            char *const argv[])
{
    enum ax_mmu_stream_mode mode;
    int id, ret;

    if (argc < 5)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    if (!strcmp(argv[4], "bypass"))
        mode = AX_MMU_STREAM_BYPASS;
    else if (!strcmp(argv[4], "fault"))
        mode = AX_MMU_STREAM_FAULT;
    else if (!strcmp(argv[4], "translate"))
        mode = AX_MMU_STREAM_TRANSLATE;
    else if (!strcmp(argv[4], "off"))
        mode = AX_MMU_STREAM_OFF;
    else
        return CMD_RET_USAGE;

    ret = ax_mmu_set_stream(id, simple_strtoul(argv[2], NULL, 0),
                            simple_strtoul(argv[3], NULL, 0), mode);
    if (ret)
        return ax_mmu_cli_fail("Setting the stream", ret);

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_map(struct cmd_tbl *cmdtp, int flag, int argc,
                         char *const argv[])
{
    u32 prot = AX_MMU_PROT_READ | AX_MMU_PROT_WRITE;
    const char *p;
    int id, ret;

    if (argc < 6)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    if (argc > 6) {
        prot = 0;
        for (p = argv[6]; *p; p++) {
            switch (*p) {
            case 'r': prot |= AX_MMU_PROT_READ; break;
            case 'w': prot |= AX_MMU_PROT_WRITE; break;
            case 'x': prot |= AX_MMU_PROT_EXEC; break;
            case 'd': prot |= AX_MMU_PROT_DEVICE; break;
            default: return CMD_RET_USAGE;
            }
        }
    }

    ret = ax_mmu_map(id, simple_strtoul(argv[2], NULL, 0),
                     simple_strtoull(argv[3], NULL, 16),
                     simple_strtoull(argv[4], NULL, 16),
                     simple_strtoull(argv[5], NULL, 16), prot);
    if (ret)
        return ax_mmu_cli_fail("Mapping", ret);

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_unmap(struct cmd_tbl *cmdtp, int flag, int argc,
                           char *const argv[])
{
    int id, ret;

    if (argc < 3)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    ret = ax_mmu_unmap_all(id, simple_strtoul(argv[2], NULL, 0));
    if (ret)
        return ax_mmu_cli_fail("Unmapping", ret);

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_lookup(struct cmd_tbl *cmdtp, int flag, int argc,
                            char *const argv[])
{
    u64 iova, pa, size;
    u32 prot;
    int id, ret;

    if (argc < 4)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    iova = simple_strtoull(argv[3], NULL, 16);
    ret = ax_mmu_lookup(id, simple_strtoul(argv[2], NULL, 0), iova, &pa,
                        &size, &prot);
    if (ret == -ENOENT) {
        printf("0x%llx is not mapped\n", iova);
        return ax_cmd_ret(ret);
    } else if (ret) {
        return ax_mmu_cli_fail("Table walk", ret);
    }

    printf("0x%llx -> 0x%llx (%s, %c%c%c%s)\n", iova, pa,
           size == 0x1000 ? "4 KiB page" :
           size == 0x200000 ? "2 MiB block" : "1 GiB block",
           prot & AX_MMU_PROT_READ ? 'r' : '-',
           prot & AX_MMU_PROT_WRITE ? 'w' : '-',
           prot & AX_MMU_PROT_EXEC ? 'x' : '-',
           prot & AX_MMU_PROT_DEVICE ? ", device" : "");

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_atos(struct cmd_tbl *cmdtp, int flag, int argc,
                          char *const argv[])
{
    u64 iova, pa, par = 0;
    bool write = false;
    int id, ret;
    uint cb;

    if (argc < 4)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    cb = simple_strtoul(argv[2], NULL, 0);
    iova = simple_strtoull(argv[3], NULL, 16);
    if (argc > 4)
        write = argv[4][0] == 'w';

    ret = ax_mmu_translate(id, cb, iova, write, &pa, &par);
    if (ret == -EFAULT) {
        printf("CB%u 0x%llx: fault, PAR 0x%016llx\n", cb, iova, par);
        return ax_cmd_ret(ret);
    } else if (ret == -EOPNOTSUPP) {
        printf("This SMMU has no ATOS; use 'ax_mmu lookup'.\n");
        return ax_cmd_ret(ret);
    } else if (ret) {
        return ax_mmu_cli_fail("ATOS", ret);
    }

    printf("CB%u 0x%llx -> 0x%llx (%s)\n", cb, iova, pa,
           write ? "write" : "read");

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_fault(struct cmd_tbl *cmdtp, int flag, int argc,
                           char *const argv[])
{
    struct ax_mmu_fault f;
    int id, ret, n = 0;

    if (argc < 2)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    while ((ret = ax_mmu_read_fault(id, &f)) > 0) {
        if (f.global)
            printf("global  sGFSR 0x%08x%s%s", f.fsr,
                   f.fsr & BIT(1) ? " USF (unmatched stream)" : "",
                   f.fsr & BIT(2) ? " SMCF (stream match conflict)" : "");
        else
            printf("CB%-5u FSR   0x%08x%s%s%s%s", f.cb, f.fsr,
                   f.fsr & BIT(1) ? " TF (translation)" : "",
                   f.fsr & BIT(2) ? " AFF (access flag)" : "",
                   f.fsr & BIT(3) ? " PF (permission)" : "",
                   f.fsr & BIT(4) ? " EF (external)" : "");
        printf("\n        SID %u, address 0x%llx, FSYNR0 0x%08x (%s)\n", f.sid,
               f.far, f.fsynr0, f.fsynr0 & BIT(4) ? "write" : "read");
        n++;

        /* A device that keeps faulting keeps the registers filled */
        if (ctrlc())
            break;
    }
    if (ret < 0)
        return ax_mmu_cli_fail("Reading faults", ret);

    printf("%d fault(s)\n", n);

    return CMD_RET_SUCCESS;
}

static int do_ax_mmu_bist(struct cmd_tbl *cmdtp, int flag, int argc,
                          char *const argv[])
{
    int id, ret;

    if (argc < 2)
        return CMD_RET_USAGE;

    id = ax_mmu_cli_id(argv[1]);
    if (id < 0)
        return CMD_RET_FAILURE;

    printf("SMMU %s self test\n", ax_mmu_name(id));
    ret = ax_mmu_bist(id);
    if (ret)
        return ax_mmu_cli_fail("SMMU self test", ret);

    printf("SMMU %s self test passed\n", ax_mmu_name(id));
    return CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_mmu,
    "list\n"
    "    - list the SMMU register blocks with IDR0 and IDR1\n"
    "ax_mmu clients\n"
    "    - list the DMA clients with their SMMU and StreamID\n"
    "ax_mmu base <smmu> <addr>\n"
    "    - set the register base of a block (hex), e.g. for 'user'\n"
    "ax_mmu info <smmu>\n"
    "    - show the ID registers, features and the current state\n"
    "ax_mmu bist <smmu>\n"
    "    - self test: bring-up, TLB sync, stage 1 table, ATOS\n"
    "ax_mmu init <smmu>\n"
    "    - enable the SMMU, every SMR and context bank off (bypass)\n"
    "ax_mmu deinit <smmu>\n"
    "    - disable the SMMU (sCR0.CLIENTPD) and free its tables\n"
    "ax_mmu usf <smmu> <bypass|fault>\n"
    "    - what the SMMU does with unmatched streams (sCR0.USFCFG)\n"
    "ax_mmu stream <smmu> <cb> <sid> <bypass|fault|translate|off>\n"
    "    - program SMR/S2CR <cb> for <sid>; translate uses context bank <cb>\n"
    "ax_mmu map <smmu> <cb> <iova> <pa> <size> [rwxd]\n"
    "    - add a mapping to the table of <cb> (hex, 4 KiB aligned;\n"
    "      r is required, d = device memory)\n"
    "ax_mmu unmap <smmu> <cb>\n"
    "    - drop every mapping of <cb>\n"
    "ax_mmu lookup <smmu> <cb> <iova>\n"
    "    - walk the table of <cb> in software\n"
    "ax_mmu atos <smmu> <cb> <iova> [r|w]\n"
    "    - let context bank <cb> translate an address (needs ATOS)\n"
    "ax_mmu fault <smmu>\n"
    "    - print and clear the recorded global and context faults\n"
    "<smmu> is a name or an index from 'ax_mmu list'");

U_BOOT_CMD_WITH_SUBCMDS(ax_mmu, "Axiado bare-metal System MMU diagnostics test",
    ax_mmu_help_text,
    U_BOOT_SUBCMD_MKENT(list, 1, 1, do_ax_mmu_list),
    U_BOOT_SUBCMD_MKENT(clients, 1, 1, do_ax_mmu_clients),
    U_BOOT_SUBCMD_MKENT(base, 3, 1, do_ax_mmu_base),
    U_BOOT_SUBCMD_MKENT(info, 2, 1, do_ax_mmu_info),
    U_BOOT_SUBCMD_MKENT(bist, 2, 1, do_ax_mmu_bist),
    U_BOOT_SUBCMD_MKENT(init, 2, 1, do_ax_mmu_init),
    U_BOOT_SUBCMD_MKENT(deinit, 2, 1, do_ax_mmu_deinit),
    U_BOOT_SUBCMD_MKENT(usf, 3, 1, do_ax_mmu_usf),
    U_BOOT_SUBCMD_MKENT(stream, 5, 1, do_ax_mmu_stream),
    U_BOOT_SUBCMD_MKENT(map, 7, 1, do_ax_mmu_map),
    U_BOOT_SUBCMD_MKENT(unmap, 3, 1, do_ax_mmu_unmap),
    U_BOOT_SUBCMD_MKENT(lookup, 4, 1, do_ax_mmu_lookup),
    U_BOOT_SUBCMD_MKENT(atos, 5, 1, do_ax_mmu_atos),
    U_BOOT_SUBCMD_MKENT(fault, 2, 1, do_ax_mmu_fault));

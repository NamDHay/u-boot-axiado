// SPDX-License-Identifier: GPL-2.0+
/*
 * EIP-197 micro-engine firmware: load the four images (OFPP, OPUE, IFPP,
 * IPUE) into every PE, clear the scratchpads, start the engines and wait for
 * each one to report ready.
 */
#include <linux/delay.h>
#include <linux/errno.h>
#include <time.h>

#include "eip_priv.h"
#include "eip_197_global_firmware.h"

/* Engine control words: the value starts the engine from the loaded image. */
#define EIP_OFPP_START		0x84e00008
#define EIP_OPUE_START		0x84e00008
#define EIP_IFPP_START		0x8fe00008
#define EIP_IPUE_START		0x87e00008
#define EIP_ENGINE_TIMEOUT	0xf
#define EIP_SYNC_MASK_BASE	0x000a0868	/* 15 words, then the start word */
#define EIP_SYNC_MASK_WORDS	15
#define EIP_SYNC_START		0x000a08a4
#define EIP_SCRATCH_ENABLE	0x09000000
#define EIP_SCRATCH_WORDS	128
#define EIP_FW_READY		1

/*
 * Version literal of an image: the word after the instruction at the DDK's
 * "version check" program counter, nibbles major.minor.patch (0x350 = 3.5.0).
 */
#define EIP_IFPP_VER_PC		0x0fe0
#define EIP_IPUE_VER_PC		0x07e0
#define EIP_OFPP_VER_PC		0x04e0
#define EIP_OPUE_VER_PC		0x04e0

/* RAM_CTRL modes: 2 = program-memory write for FPP, 1 = for PUE */
#define EIP_RAM_FPP		2
#define EIP_RAM_PUE		1

static void eip_fw_load(u32 ctl, u32 ram_ctl, u32 ram_mode, const u32 *img, u32 n)
{
    u32 i;

    eip_wr_n(ctl, EIP_PE_STRIDE, EIP_NPE, 1);
    eip_wr_n(ram_ctl, EIP_PE_STRIDE, EIP_NPE, ram_mode);
    for (i = 0; i < n; i++)
        eip_write_word(EIP_CS_RAM_BASE + i * 4, img[i]);
    eip_wr_n(ram_ctl, EIP_PE_STRIDE, EIP_NPE, 0);
}

static void eip_fw_print_version(const char *name, const u32 *img, u32 n, u32 pc)
{
    u32 v = pc + 1 < n ? img[pc + 1] : 0;

    printf("EIP %s firmware %u.%u.%u\n", name, (v >> 8) & 0xf, (v >> 4) & 0xf, v & 0xf);
}

static void eip_scratch_clear(u32 ctl, u32 ram)
{
    int pe, i;

    for (pe = 0; pe < EIP_NPE; pe++) {
        eip_write_word(ctl + pe * EIP_PE_STRIDE, EIP_SCRATCH_ENABLE);
        for (i = 0; i < EIP_SCRATCH_WORDS; i++)
            eip_write_word(ram + pe * EIP_PE_STRIDE + i * 4, 0);
    }
}

/* One engine per PE reports EIP_FW_READY in its scratchpad status word. */
static int eip_fw_wait(const char *name, u32 ram, u32 status_off)
{
    int pe, ret = 0;

    for (pe = 0; pe < EIP_NPE; pe++) {
        u32 base = ram + pe * EIP_PE_STRIDE, st;
        ulong t0 = get_timer(0);

        while ((st = eip_read_word(base + status_off)) != EIP_FW_READY &&
               get_timer(t0) < EIP_FW_TIMEOUT_MS)
            udelay(100);

        if (st != EIP_FW_READY) {
            printf("EIP %s%d firmware not ready (status 0x%x)\n", name, pe, st);
            ret = -ETIMEDOUT;
        }
    }
    return ret;
}

int eip_fw_start(void)
{
    int i, ret = 0;

    eip_fw_load(PE_0_OCE_FPP_CTRL, PE_0_OCE_RAM_CTRL, EIP_RAM_FPP, ofpp_data_arr, 1261);
    eip_fw_print_version("OFPP", ofpp_data_arr, 1261, EIP_OFPP_VER_PC);
    eip_fw_load(PE_0_OCE_PUE_CTRL, PE_0_OCE_RAM_CTRL, EIP_RAM_PUE, opue_data_arr, 1259);
    eip_fw_print_version("OPUE", opue_data_arr, 1259, EIP_OPUE_VER_PC);
    eip_scratch_clear(PE_0_OCE_SCRATCH_CTRL, PE_0_OCE_SCRATCH_RAM);
    eip_fw_load(PE_0_ICE_FPP_CTRL, PE_0_ICE_RAM_CTRL, EIP_RAM_FPP, ifpp_data_arr, 4077);
    eip_fw_print_version("IFPP", ifpp_data_arr, 4077, EIP_IFPP_VER_PC);
    eip_fw_load(PE_0_ICE_PUE_CTRL, PE_0_ICE_RAM_CTRL, EIP_RAM_PUE, ipue_data_arr, 2034);
    eip_fw_print_version("IPUE", ipue_data_arr, 2034, EIP_IPUE_VER_PC);
    eip_scratch_clear(PE_0_ICE_SCRATCH_CTRL, PE_0_ICE_SCRATCH_RAM);

    /* engine sync mask, then start the engines */
    for (i = 0; i < EIP_SYNC_MASK_WORDS; i++)
        eip_write_word(EIP_SYNC_MASK_BASE + i * 4, 0xffffffff);
    eip_write_word(EIP_SYNC_START, 0);

    eip_wr_n(PE_0_OCE_FPP_TIMEOUT_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_ENGINE_TIMEOUT);
    eip_wr_n(PE_0_OCE_PUE_TIMEOUT_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_ENGINE_TIMEOUT);
    eip_wr_n(PE_0_OCE_FPP_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_OFPP_START);
    eip_wr_n(PE_0_OCE_PUE_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_OPUE_START);
    eip_wr_n(PE_0_ICE_FPP_TIMEOUT_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_ENGINE_TIMEOUT);
    eip_wr_n(PE_0_ICE_PUE_TIMEOUT_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_ENGINE_TIMEOUT);
    eip_wr_n(PE_0_ICE_FPP_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_IFPP_START);
    eip_wr_n(PE_0_ICE_PUE_CTRL, EIP_PE_STRIDE, EIP_NPE, EIP_IPUE_START);

    ret |= eip_fw_wait("IFPP", PE_0_ICE_SCRATCH_RAM, IFPP_FW_STATUS);
    ret |= eip_fw_wait("IPUE", PE_0_ICE_SCRATCH_RAM, IPUE_FW_STATUS);
    ret |= eip_fw_wait("OFPP", PE_0_OCE_SCRATCH_RAM, OFPP_FW_STATUS);
    ret |= eip_fw_wait("OPUE", PE_0_OCE_SCRATCH_RAM, OPUE_FW_STATUS);

    return ret ? -ETIMEDOUT : 0;
}

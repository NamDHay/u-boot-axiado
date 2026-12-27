// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <asm/io.h>
#include <stdio.h>
#include <linux/delay.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>

#include "ax_diag.h"
#include "ax_sgpio.h"
#include "axiado_sgpio.h"

#define CONFIG_SGPIO_SPEED      3125000    /* default, 3.125MHz */

/* Shift clock = ref clock / (PRESET + 1): 12-bit PRESET, at most half the ref clock */
#define AX_SGPIO_MIN_DIV        2
#define AX_SGPIO_MAX_DIV        4096

#define AX_SGPIO_MAX_DATA_LEN   16
#define AX_SGPIO_MAX_PIN        512

#define SEND_LEN_REG_POS    0
#define RECV_LEN_REG_POS    15

//============ SGPIO ================
#define REG_SGPIO_SLICE_MUX_CFG0_ADRS_OFFSET           0x0000
#define REG_SGPIO_SLICE_MUX_CFG1_ADRS_OFFSET           0x0004
#define REG_SGPIO_SLICE_MUX_CFG2_ADRS_OFFSET           0x0008
#define REG_SGPIO_SLICE_MUX_CFG3_ADRS_OFFSET           0x000C
#define REG_SGPIO_SLICE_MUX_CFG4_ADRS_OFFSET           0x0010
#define REG_SGPIO_REG_LD_ADRS_OFFSET                   0x0014
#define REG_SGPIO_REG_DO_ADRS_OFFSET                   0x0054
#define REG_SGPIO_REG_DI_ADRS_OFFSET                   0x0094
#define REG_SGPIO_REG_OE_ADRS_OFFSET                   0x00D4
#define REG_SGPIO_REG_SS_LD_W_ADRS_OFFSET              0x00D8
#define REG_SGPIO_REG_SS_LD_R_ADRS_OFFSET              0x0118
#define REG_SGPIO_REG_SS_DO_ADRS_OFFSET                0x0158
#define REG_SGPIO_REG_SS_DI_ADRS_OFFSET                0x0198
#define REG_SGPIO_REG_SS_OE_ADRS_OFFSET                0x01D8
#define REG_SGPIO_PRESET0_ADRS_OFFSET                  0x01DC
#define REG_SGPIO_PRESET1_ADRS_OFFSET                  0x01E0
#define REG_SGPIO_PRESET2_ADRS_OFFSET                  0x01E4
#define REG_SGPIO_PRESET3_ADRS_OFFSET                  0x01E8
#define REG_SGPIO_PRESET4_ADRS_OFFSET                  0x01EC
#define REG_SGPIO_COUNT0_ADRS_OFFSET                   0x01F0
#define REG_SGPIO_COUNT1_ADRS_OFFSET                   0x01F4
#define REG_SGPIO_COUNT2_ADRS_OFFSET                   0x01F8
#define REG_SGPIO_COUNT3_ADRS_OFFSET                   0x01FC
#define REG_SGPIO_COUNT4_ADRS_OFFSET                   0x0200
#define REG_SGPIO_POS0_ADRS_OFFSET                     0x0204
#define REG_SGPIO_POS1_ADRS_OFFSET                     0x0208
#define REG_SGPIO_POS2_ADRS_OFFSET                     0x020C
#define REG_SGPIO_POS3_ADRS_OFFSET                     0x0210
#define REG_SGPIO_POS4_ADRS_OFFSET                     0x0214
#define REG_SGPIO_CTRL_ENABLE_ADRS_OFFSET              0x0218
#define REG_SGPIO_CTRL_ENABLE_POS_ADRS_OFFSET          0x021C
#define REG_SGPIO_CTRL_DISABLE_ADRS_OFFSET             0x0220
#define REG_SGPIO_MASK_ADRS_OFFSET                     0x0224
#define REG_SGPIO_STATUS_ADRS_OFFSET                   0x0228
#define REG_SGPIO_ALIGN_ADRS_OFFSET                    0x22C 

struct axiado_sgpio_priv {
    int ngpios;
    u32 preset;     /* shift clock divider - 1 */
};

void axiado_sgpio_interrupt_handler(void *arg)
{
    struct ax_sgpio_ctrl *c = arg;

    if (!c)
        return;

    return;
}

/* A 512-bit frame takes 21 ms at the slowest shift clock */
#define AX_SGPIO_TIMEOUT_MS     100

/* Poll (reg & mask) == mask, bounded by AX_SGPIO_TIMEOUT_MS. */
static int axiado_sgpio_wait_bits(struct ax_sgpio_ctrl *c, u32 off, u32 mask,
        const char *what)
{
    u32 val;
    int ret;

    ret = readl_poll_sleep_timeout(c->base + off, val,
            (val & mask) == mask, 1,
            AX_SGPIO_TIMEOUT_MS * 1000);
    if (ret)
        printf("SGPIO: timeout waiting for %s (reg 0x%03x = 0x%08x, want 0x%08x)\n",
                what, off, val, mask);

    return ret;
}

static int axiado_sgpio_request(struct ax_sgpio_ctrl *c, u16 total_pin, u32 speed_hz) {
    struct axiado_sgpio_priv *p = c->priv;
    u32 div;

    if (total_pin > AX_SGPIO_MAX_PIN)
        return -EINVAL;

    if ((total_pin % 32) != 0)
        return -EINVAL;

    if (speed_hz > c->desc->ref_clk_hz / AX_SGPIO_MIN_DIV)
        return -EINVAL;

    /* Round the divider up: never run faster than requested */
    div = DIV_ROUND_UP(c->desc->ref_clk_hz, speed_hz ? speed_hz : CONFIG_SGPIO_SPEED);
    if (div > AX_SGPIO_MAX_DIV)
        return -EINVAL;

    p->ngpios = total_pin;
    p->preset = div - 1;

    return 0;
}

static int axiado_sgpio_set_value(struct ax_sgpio_ctrl *c, const u32 *data_out_slice, size_t len) {
    struct axiado_sgpio_priv *p = c->priv;
    u32 load_data = 0x7fffffff;
    u32 preset_val;
    u32 count_val;
    u32 pos_val;
    int i, ret;

    if ((len * 32) > p->ngpios) {
        printf("Invalid data len\n");
        return -EINVAL;
    }

    pos_val = (((len * 0x20) - 1) << 16) | ((len * 0x20) - 1);
    preset_val = p->preset;
    count_val = p->preset;

    printf("pos_val = 0x%08x\n", pos_val);
    printf("preset_val = 0x%08x\n", preset_val);
    printf("count_val = 0x%08x\n", count_val);

    /*Configuration slice-0(A) for clk_generation*/
    writel(0x306, c->base + REG_SGPIO_SLICE_MUX_CFG0_ADRS_OFFSET); /* bit4 = 0:CTRL_EN_POS */
    writel(preset_val, c->base + REG_SGPIO_PRESET0_ADRS_OFFSET);
    writel(count_val, c->base + REG_SGPIO_COUNT0_ADRS_OFFSET);
    writel(pos_val, c->base + REG_SGPIO_POS0_ADRS_OFFSET);

    /*Configuration slice-1(B) for load_capture*/
    writel(0x304, c->base + REG_SGPIO_SLICE_MUX_CFG1_ADRS_OFFSET);
    for (i = 0; i < len; i++) {
        /* shift reg 0xfffffffe */
        writel(load_data, c->base + REG_SGPIO_REG_LD_ADRS_OFFSET + i * 4); 
        /* shift reg ss (master mode) 0xfffffffe */
        writel(load_data, c->base + REG_SGPIO_REG_SS_LD_W_ADRS_OFFSET + i * 4);
    }
    writel(preset_val, c->base + REG_SGPIO_PRESET1_ADRS_OFFSET);
    writel(count_val, c->base + REG_SGPIO_COUNT1_ADRS_OFFSET);
    writel(pos_val, c->base + REG_SGPIO_POS1_ADRS_OFFSET);

    /*Configurating slice-2(C), dout to pin2*/
    writel(0x304, c->base + REG_SGPIO_SLICE_MUX_CFG2_ADRS_OFFSET);
    for (i = 0; i < len; i++) {
        writel(data_out_slice[i], c->base + REG_SGPIO_REG_DO_ADRS_OFFSET + i * 4);
        writel(data_out_slice[i], c->base + REG_SGPIO_REG_SS_DO_ADRS_OFFSET + i * 4);
    }

    writel(preset_val, c->base + REG_SGPIO_PRESET2_ADRS_OFFSET);
    writel(count_val, c->base + REG_SGPIO_COUNT2_ADRS_OFFSET);
    writel(pos_val, c->base + REG_SGPIO_POS2_ADRS_OFFSET);

    /*Configurating slice-3(D), din to pin3*/
    writel(0x144, c->base + REG_SGPIO_SLICE_MUX_CFG3_ADRS_OFFSET); //0x14C note bit 6:0x104 or 0x304
    writel(preset_val, c->base + REG_SGPIO_PRESET3_ADRS_OFFSET);
    writel(count_val, c->base + REG_SGPIO_COUNT3_ADRS_OFFSET);
    writel(pos_val, c->base + REG_SGPIO_POS3_ADRS_OFFSET);

    /*Configuration slice-4(E) (OE for output pin)*/
    writel(0x104, c->base + REG_SGPIO_SLICE_MUX_CFG4_ADRS_OFFSET);
    writel(0xffffffff, c->base + REG_SGPIO_REG_OE_ADRS_OFFSET);
    writel(0xffffffff, c->base + REG_SGPIO_REG_SS_OE_ADRS_OFFSET);
    writel(preset_val, c->base + REG_SGPIO_PRESET4_ADRS_OFFSET);
    writel(count_val, c->base + REG_SGPIO_COUNT4_ADRS_OFFSET);
    writel(pos_val, c->base + REG_SGPIO_POS4_ADRS_OFFSET);

    writel(0xffff, c->base + REG_SGPIO_CTRL_ENABLE_ADRS_OFFSET);
    writel(0xffff, c->base + REG_SGPIO_CTRL_ENABLE_POS_ADRS_OFFSET);

    for (i = 0; i < 3; i++) {
        ret = axiado_sgpio_wait_bits(c, REG_SGPIO_STATUS_ADRS_OFFSET,
                0x00000140, "STATUS");
        if (ret)
            return ret;
    }

    return 0;
}

static int axiado_sgpio_get_value(struct ax_sgpio_ctrl *c, u32 *data_in_slice, size_t len) {
    struct axiado_sgpio_priv *p = c->priv;
    u32 preset_val;
    u32 count_val;
    u32 pos_val;
    int i, ret;

    if ((len * 32) > p->ngpios) {
        printf("Invalid data len\n");
        return -EINVAL;
    }

    pos_val = (((len * 0x20) - 1) << 16) | ((len * 0x20) - 1);
    preset_val = p->preset;
    count_val = p->preset;

    printf("pos_val = 0x%08x\n", pos_val);
    printf("preset_val = 0x%08x\n", preset_val);
    printf("count_val = 0x%08x\n", count_val);

    /*Configurating slice-3(D), din to pin3*/
    writel(0x14C, c->base + REG_SGPIO_SLICE_MUX_CFG3_ADRS_OFFSET); //0x14C note bit 6:0x104 or 0x304
    writel(preset_val, c->base + REG_SGPIO_PRESET3_ADRS_OFFSET);
    writel(count_val, c->base + REG_SGPIO_COUNT3_ADRS_OFFSET);
    writel(pos_val, c->base + REG_SGPIO_POS3_ADRS_OFFSET);

    /*Configuration slice-1(B) for load_capture*/
    writel(0x14C, c->base + REG_SGPIO_SLICE_MUX_CFG1_ADRS_OFFSET);
    writel(preset_val, c->base + REG_SGPIO_PRESET1_ADRS_OFFSET);
    writel(count_val, c->base + REG_SGPIO_COUNT1_ADRS_OFFSET);
    writel(pos_val, c->base + REG_SGPIO_POS1_ADRS_OFFSET);

    writel(0xffff, c->base + REG_SGPIO_CTRL_ENABLE_ADRS_OFFSET);
    writel(0xffff, c->base + REG_SGPIO_CTRL_ENABLE_POS_ADRS_OFFSET);

    for (i = 0; i < 3; i++) {
        ret = axiado_sgpio_wait_bits(c, REG_SGPIO_STATUS_ADRS_OFFSET,
                0x00000140, "STATUS");
        if (ret)
            return ret;
    }

    writel(0x3, c->base + REG_SGPIO_ALIGN_ADRS_OFFSET);

    ret = axiado_sgpio_wait_bits(c, REG_SGPIO_ALIGN_ADRS_OFFSET,
            0x00000004, "ALIGN");
    if (ret)
        return ret;

    ret = axiado_sgpio_wait_bits(c, REG_SGPIO_STATUS_ADRS_OFFSET,
            0x00000140, "STATUS");
    if (ret)
        return ret;

    for (int i = 0; i < len; i++) {
        data_in_slice[i] = readl(
                c->base + REG_SGPIO_REG_SS_DI_ADRS_OFFSET + (0x3C - i * 4));
    }
    return 0;
}

static const struct ax_sgpio_ops axiado_sgpio_ops = {
    .request = axiado_sgpio_request,
    .set_value = axiado_sgpio_set_value,
    .get_value = axiado_sgpio_get_value,
};

const struct ax_sgpio_driver axiado_sgpio_driver = {
    .name = "axiado-sgpio",
    .ops = &axiado_sgpio_ops,
    .priv_size = sizeof(struct axiado_sgpio_priv),
};

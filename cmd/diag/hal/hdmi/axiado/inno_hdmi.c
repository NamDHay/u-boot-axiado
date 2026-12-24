// SPDX-License-Identifier: GPL-2.0+
/*
 * Axiado HDMI TX Driver
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>
#include <asm/io.h>
#include <linux/printk.h>
#include <time.h>
#include <linux/delay.h>
#include <linux/iopoll.h>

#include "ax_diag.h"
#include "ax_hdmi_phy.h"
#include "inno_hdmi.h"

#define HDMI_BIST_TIMEOUT_MS	10000
#define HDMI_BIST_POLL_US	1000

static int inno_hdmi_power_on(struct ax_hdmi_phy_ctrl *c)
{
    void __iomem *base_addr = c->base;

	writel(HDMI_SYS_PWR_ON, base_addr + HDMI_SYS_CTRL);
    return 0;
}

static int inno_hdmi_power_off(struct ax_hdmi_phy_ctrl *c)
{
    void __iomem *base_addr = c->base;

	writel(HDMI_SYS_PWR_LOW, base_addr + HDMI_SYS_CTRL);
    return 0;
}

static int inno_hdmi_reset(struct ax_hdmi_phy_ctrl *c)
{
    inno_hdmi_power_off(c);
	mdelay(100);
    inno_hdmi_power_on(c);
    return 0;
}

static int inno_hdmi_video_bist(struct ax_hdmi_phy_ctrl *c)
{
    void __iomem *base_addr = c->base;
    u32 val;
    int ret;

    printf("Polling Hot-Plug detect: ");
    ret = readl_poll_sleep_timeout(base_addr + HDMI_HDP, val, (val == 0xB2),
                                   HDMI_BIST_POLL_US,
                                   HDMI_BIST_TIMEOUT_MS * 1000);
    if (ret) {
        printf(" timeout\n");
        printf("HPD = 0x%08x\r\n", val);
        printf("Please check the HDMI/DP cable and connector\r\n");
        return ret;
    }
    writel(0x32, base_addr + HDMI_HDP);
    printf(" detected\n");

    /* turn on bias circuit*/
    writel(TURN_ON_BIAS_CKT, base_addr + HDMI_BIAS_CIRCUIT);
    /* turn on rxsense  detection  circuit */
    mdelay(100);
    writel(RX_SENSE_DET_YES, base_addr + HDMI_RX_SENSE);

    /* wait for RX sense detection result */
    printf("Polling detect RX sense: ");
    ret = readl_poll_sleep_timeout(base_addr + HDMI_RX_SENSE_STATUS, val, val,
                                   HDMI_BIST_POLL_US,
                                   HDMI_BIST_TIMEOUT_MS * 1000);
    if (ret) {
        printf(" timeout\n");
        printf("RX sense = 0x%08x\r\n", val);
        printf("Please check the HDMI/DP cable and connector\r\n");
        return ret;
    }
    printf(" detected\n");

    // turn on pre-PLL (set 0x1a0[0] to 1’b0) and post-PLL (set 0x1aa[0] to 1’b0) with correct configuration.
    clrbits_le32(base_addr + PLL_PRE_REG, BIT(0));
    clrbits_le32(base_addr + PLL_POST_REG, BIT(0));

    printf("Polling check Pre-PLL status: ");
    ret = readl_poll_sleep_timeout(base_addr + PLL_PRE_LOCK_STAT_REG, val, val,
                                   HDMI_BIST_POLL_US,
                                   HDMI_BIST_TIMEOUT_MS * 1000);
    if (ret) {
        printf(" timeout. Status is 0x%08x\n", val);
        return ret;
    }
    printf(" LOCK\n");

    printf("Polling check Post-PLL status: ");
    ret = readl_poll_sleep_timeout(base_addr + PLL_POST_LOCK_STAT_REG, val, val,
                                   HDMI_BIST_POLL_US,
                                   HDMI_BIST_TIMEOUT_MS * 1000);
    if (ret) {
        printf(" timeout. status is 0x%08x\n", val);
        return ret;
    }
    printf(" LOCK\n");

    /* turn on LDO */
    writel(0x7, base_addr + HDMI_LDO);
    mdelay(100);

    /* turn on serializer */
    writel(0x71, base_addr + HDMI_SERIAL);
    mdelay(100);

    /* enable BIST test */
    writel(0x0, base_addr + HDMI_VBIST);
    mdelay(100);

    /* Send initialization command */
    writel(0x63, base_addr + HDMI_SYS_CTRL);
    mdelay(100);

    /* power on  */
    writel(0x61, base_addr + HDMI_SYS_CTRL);
    mdelay(100);

    /* Synchronization enable */
    writel(0x0, base_addr + HDMI_SYNC_REG);
    mdelay(100);
    writel(0x1, base_addr + HDMI_SYNC_REG);
    mdelay(100);

    /* turn on TMDS driver */
    writel(0x8f, base_addr + HDMI_TMDS_SYS_CTL);
    mdelay(100);

    return 0;
}

static int inno_hdmi_phy_bist(struct ax_hdmi_phy_ctrl *c)
{
    void __iomem *base_addr = c->base2;
    u32 reg = 0;
    int ret;

    /* printf("Check register before execute BIST\n"); */
    /* val = readl(base_addr + 0x40); */
    /* printf("Reg 0x40 ==> 0x%08x\r\n", val); */
    /* val = readl(base_addr + 0x44); */
    /* printf("Reg 0x44 ==> 0x%08x\r\n", val); */

    /* Disable BIST */
    writel(0x0, base_addr + 0x40);
    /* Select BIST */
    writel(0x1, base_addr + 0x40);

    /* Assert reset */
    writel(0xAB3, base_addr + 0x44);

    //should delay > 2Tclk
    mdelay(1);

    /* Deassert reset */
    writel(0x0, base_addr + 0x44);

    //should delay > 20 Tclk
    mdelay(1);

    /* BIST Enable */
    writel(0x3, base_addr + 0x40);
    writel(0x1, base_addr + 0x40);

    /* Wait for DONE or timeout */
    printf("Polling BIST status: ");
    ret = readl_poll_sleep_timeout(base_addr + 0x40, reg, reg & BIT(4),
                                   HDMI_BIST_POLL_US,
                                   HDMI_BIST_TIMEOUT_MS * 1000); // cover 132k Tclk
    if (ret) {
        printf(" timeout. Reg 0x40 = 0x%08x\n", reg);
        return ret;
    }
    printf (" OK\n");


    /* Exit BIST mode */
    writel(0x0, base_addr + 0x40);

    /* Check PASS */
    if ((reg & (1 << 4)) && (reg & (1 << 5)))
        return 0;

    return -EAGAIN;
}

static int inno_hdmi_bist(struct ax_hdmi_phy_ctrl *c)
{
    int ret;
#ifdef CONFIG_AXIADO_AX3005
    printf("Start HDMI BIST test\n");
    ret = inno_hdmi_phy_bist(c);
    if (ret)
        return ret;
#endif

    printf("Start HDMI VIDEO BIST test\n");
    ret = inno_hdmi_video_bist(c);
    if (ret)
        return ret;

    return 0;
}

static const struct ax_hdmi_phy_ops inno_hdmi_ops = {
    .reset = inno_hdmi_reset,
    /* .init = , */
    /* .deinit = , */

    .power_on = inno_hdmi_power_on,
    .power_off = inno_hdmi_power_off,
    /* .set_mode = , */

    .bist = inno_hdmi_bist,
};

const struct ax_hdmi_phy_driver inno_hdmi_driver = {
    .name = "inno-hdmi",
    .ops = &inno_hdmi_ops,
};

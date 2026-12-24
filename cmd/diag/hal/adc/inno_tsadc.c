// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Bare-metal AX3000 temperature sensor ADC (TSADC) driver (polled).
 */

#include <dm.h>
#include <log.h>
#include <asm/io.h>
#include <linux/bitops.h>
#include <linux/bitfield.h>
#include <linux/iopoll.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/kernel.h>

#include "ax_diag.h"
#include "ax_adc.h"
#include "inno_tsadc.h"

/* Register offsets from TSADC (PMON) base */
#define REG_TSADC_MODE_ADRS_OFFSET 	        0x000
#define REG_TSADC_FUNC_CTRL_ADRS_OFFSET 	0x004
#define REG_TSADC_BIST_CTRL_ADRS_OFFSET 	0x008
#define REG_TSADC_AVERAGE_DOUT_ADRS_OFFSET 	0x00c
#define REG_TSADC_INTR_MASK_ADRS_OFFSET 	0x010
#define REG_TSADC_INTR_STATUS_ADRS_OFFSET 	0x014
#define REG_TSADC_MAX_THRESHOLD_ADRS_OFFSET	0x018
#define REG_TSADC_ERROR_VALUE_ADRS_OFFSET 	0x01c
#define REG_TSADC_ANA_REG_ADRS_OFFSET 	    0x020
#define REG_TSADC_TSEN_TRIM_ADRS_OFFSET 	0x024
#define REG_TSADC_SEL_ADRS_OFFSET 	        0x028
#define REG_TSADC_TSEN_EN_ADRS_OFFSET 	    0x02c
#define REG_TSADC_EN_ADRS_OFFSET 	        0x030

#define AX_TSADC_ENABLE 0x1
#define AX_TSADC_RD_TIMEOUT 1000

static bool ax_tsadc_is_enabled(void __iomem *base)
{
	return readl(base + REG_TSADC_EN_ADRS_OFFSET) &
	       AX_TSADC_ENABLE;
}

/* Power up the temperature sensor of @channel (if needed) */
static int ax_tsadc_enable_channel(void __iomem *base)
{
	if (ax_tsadc_is_enabled(base)) {
		return 0;
	}

    writel(0x0, base + REG_TSADC_INTR_MASK_ADRS_OFFSET);        /* Enable loop_done mask */
    writel(0x1, base + REG_TSADC_TSEN_EN_ADRS_OFFSET);          /* Enable bandgap circuit */
    writel(0x6, base + REG_TSADC_ANA_REG_ADRS_OFFSET);          /* Enable temperature buffer */

    mdelay(100);

    writel(0x1, base + REG_TSADC_EN_ADRS_OFFSET);               /* Enable Temp sensor */
    writel(0x0, base + REG_TSADC_SEL_ADRS_OFFSET);              /* Select temp */
    writel(0x0, base + REG_TSADC_MODE_ADRS_OFFSET);             /* Mode = 0, function mode */

	if (!ax_tsadc_is_enabled(base)) {
		log_err("TSADC initialize failed\n");
		return -AX_ADC_ERR_INIT;
	}

	return 0;
}

/* Wait for the loop-done interrupt status and read the averaged result */
static int ax_tsadc_convert(void __iomem *base, unsigned int *data)
{
	u32 reg;
    int ret;

    writel(0x100001, base + REG_TSADC_FUNC_CTRL_ADRS_OFFSET);   /* Start Temp sensor */

    ret = readl_poll_timeout(base + REG_TSADC_INTR_STATUS_ADRS_OFFSET, 
            reg, (reg & 0x2) == 0x2,
            AX_TSADC_RD_TIMEOUT);
    if (ret)
        return -AX_ADC_ERR_TIMEOUT;

    *data = readl(base + REG_TSADC_AVERAGE_DOUT_ADRS_OFFSET);
    writel(0x2, base + REG_TSADC_INTR_STATUS_ADRS_OFFSET);          /* Clear ISR */

	return 0;
}

static int inno_tsadc_start_channel(struct ax_adc_ctrl *c, int channel)
{
	return ax_tsadc_enable_channel(c->base);
}

static int inno_tsadc_channel_data(struct ax_adc_ctrl *c, int channel, unsigned int *data)
{
	if (!data)
		return -EINVAL;

	return ax_tsadc_convert(c->base, data);
}

/* Stop the conversion loop and power down this sensor */
static int inno_tsadc_stop(struct ax_adc_ctrl *c)
{
	writel(0x0, c->base + REG_TSADC_EN_ADRS_OFFSET);
	writel(0x0, c->base + REG_TSADC_TSEN_EN_ADRS_OFFSET);

	return 0;
}

static const struct ax_adc_ops inno_tsadc_ops = {
	.start_channel	= inno_tsadc_start_channel,
	.channel_data	= inno_tsadc_channel_data,
	.stop		= inno_tsadc_stop,
};

const struct ax_adc_driver inno_tsadc_driver = {
	.name = "inno-tsadc",
	.ops = &inno_tsadc_ops,
};

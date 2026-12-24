// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy namhuyngn03@gmail.com
 */

#include <dm.h>
#include <asm/io.h>
#include <stdio.h>
#include <stdbool.h>

#include "ax_diag.h"
#include "ax_pwm.h"
#include "cdns_pwm.h"

/* PWM Register offsets */
#define AX_PWM_CNTRL     0x0000
#define AX_PWM_PERIOD    0x0004
#define AX_PWM_HIGH      0x0008

/* PWM Channels */
#define AX_PWM_NUM 0x10

/* Period and Dutycycle Range */
#define PERIOD_MIN_VAL (-2)
#define PERIOD_MAX_VAL 0xFFFFFFFE
#define DUTYCYCLE_MIN_VAL (-1)
#define DUTYCYCLE_MAX_VAL 0xFFFFFFFD

/* Control Register Bits */
#define PWM_CTRL_ENABLE 0x1
#define PWM_CTRL_DISABLE 0x0

static int cdns_pwm_set_config(struct ax_pwm_ctrl *c, uint period_ns,
        uint duty_ns) {
    void __iomem *base = c->base;

    printf("axiado: Config PWM%u %d/%d\n", c->desc->id, duty_ns, period_ns);
    if ((period_ns <= PERIOD_MIN_VAL) || /* Checking period minimum value */
	    (period_ns >= PERIOD_MAX_VAL) || /* Checking period maximum value */
	    (duty_ns <=
	     DUTYCYCLE_MIN_VAL) || /* Checking dutycycle minimum value */
	    (duty_ns >=
	     DUTYCYCLE_MAX_VAL)) { /* Checking dutycyle maximum value */
		printf("axiado: PWM: Invalid period or dutycycle values\n");
		return -EINVAL;
	}

	/* Setting period */
	writel(period_ns, (base + AX_PWM_PERIOD));
	/* Setting duty cycle */
	writel(duty_ns, (base + AX_PWM_HIGH));

    return 0;
}

static int cdns_pwm_set_enable(struct ax_pwm_ctrl *c, bool enable) {
    void __iomem *base = c->base;

	printf("axiado: PWM: Enabling PWM\n");
    if (enable)
        writel(PWM_CTRL_ENABLE, (base + AX_PWM_CNTRL));
    else
        writel(PWM_CTRL_DISABLE, (base + AX_PWM_CNTRL));

    return 0;
}

static const struct ax_pwm_ops cdns_pwm_ops = {
    .set_config = cdns_pwm_set_config,
    .set_enable = cdns_pwm_set_enable,
};

const struct ax_pwm_driver cdns_pwm_driver = {
    .name = "cdns-pwm",
    .ops = &cdns_pwm_ops,
};

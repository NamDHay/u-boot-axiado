// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <asm/io.h>
#include <stdio.h>
#include <div64.h>
#include <irq_func.h>

#include "ax_diag.h"
#include "ax_wdt.h"
#include "axiado_wdt.h"

#define TIME_PER_TICK 10 /* 10ns */

#define AX_WDT_ENA_REG          0x0
#define AX_WDT_SEED_REG	        0x4
#define AX_WDT_RESTART_REG      0x8
#define AX_WDT_STATUS_REG       0xC

#define AX_WDT_SEED				 0x1FFFF
#define AX_MAX_WDT_SEED			 0x3FFFFF
#define MAX_SEED_VAL	 AX_MAX_WDT_SEED
#define DEFAULT_SEED_VAL AX_WDT_SEED

struct axiado_wdt_priv {
    bool rst;
};

static int axiado_wdt_reset(struct ax_wdt_ctrl *c);

void axiado_wdt_interrupt_handler(void *arg)
{
    struct ax_wdt_ctrl *c = arg;
    struct axiado_wdt_priv *p;

    if (!c)
        return;

    p = c->priv;
    printf("WDT Interrupt Trigger\n");
    if (p->rst)
        axiado_wdt_reset(c);
}

/**
 * axiado_wdt_start - Enable and start the watchdog.
 *
 * @timeout: Timeout value
 *
 * Return: Upon success 0, failure -1.
 */
static int axiado_wdt_start(struct ax_wdt_ctrl *c, u64 timeout)
{
    u64 count;

    irq_install_handler(IRQ_VEC(c->desc->irq, IRQ_TRIGGER_EDGE),
            axiado_wdt_interrupt_handler, c);

    /* Make sure the WDT is disabled before configuring. */
    writel(0x0, c->base + AX_WDT_ENA_REG);

    count = (timeout * 1000000) / TIME_PER_TICK ; /* Timeout value in ns */
    count = count >> 12;

    if (count > AX_MAX_WDT_SEED)
        count = AX_MAX_WDT_SEED;

    printf("%s: timeout %lldms\n", __func__, timeout);
    writel(count, c->base + AX_WDT_SEED_REG);

	/* Set the Enable Bit for WDT */
    writel(0x1, c->base + AX_WDT_ENA_REG);

    /* Need to do this, else the WDT will not start */
    writel(0x1, c->base + AX_WDT_RESTART_REG);

    return 0;
}

/**
 * axiado_wdt_stop - Stop the watchdog.
 *
 * @dev: Watchdog device
 *
 * Read the contents of the Enable register, clear the WDEN bit in the register
 *
 * Return: Always 0
 */
static int axiado_wdt_stop(struct ax_wdt_ctrl *c)
{

    writel(0x0, c->base + AX_WDT_ENA_REG);

    return 0;
}

/**
 * axiado_wdt_reset - Reload the watchdog timer (i.e. pat the watchdog).
 *
 * Write the restart bit to the restart register.
 *
 * Return: Always 0
 */
static int axiado_wdt_reset(struct ax_wdt_ctrl *c)
{

    writel(0x1, c->base + AX_WDT_RESTART_REG);

    return 0;
}

static const struct ax_wdt_ops axiado_wdt_ops = {
    .start = axiado_wdt_start,
    .stop = axiado_wdt_stop,
    .reset = axiado_wdt_reset,
};

const struct ax_wdt_driver axiado_wdt_driver = {
    .name = "axiado-wdt",
    .ops = &axiado_wdt_ops,
    .priv_size = sizeof(struct axiado_wdt_priv),
};

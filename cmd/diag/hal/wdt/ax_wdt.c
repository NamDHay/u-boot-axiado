// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <malloc.h>
#include <mapmem.h>
#include <stdio.h>
#include <asm/io.h>

#include "ax_pinmux.h"
#include "ax_wdt.h"

static struct ax_wdt_ctrl ax_wdt_ctrls[AX_WDT_MAX];

static const struct ax_wdt_desc *ax_wdt_find_desc(uint id)
{
	const struct ax_wdt_desc *d =
		ll_entry_start(struct ax_wdt_desc, ax_wdt_desc);
	int i, n = ll_entry_count(struct ax_wdt_desc, ax_wdt_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

struct ax_wdt_ctrl *ax_wdt_get(uint id)
{
	const struct ax_wdt_desc *d;
	struct ax_wdt_ctrl *c;
	int ret;

	if (id >= AX_WDT_MAX)
		return NULL;

	c = &ax_wdt_ctrls[id];
	if (c->probed)
		return c;

	d = ax_wdt_find_desc(id);
	if (!d || !d->drv || !d->drv->ops)
		return NULL;

	c->desc = d;
	c->base = map_sysmem(d->base, 0);
	c->priv = NULL;
	if (d->drv->priv_size) {
		c->priv = calloc(1, d->drv->priv_size);
		if (!c->priv)
			return NULL;
	}

	if (d->pinmux)
		ax_pinmux_set_state(d->pinmux);

	if (d->drv->ops->probe) {
		ret = d->drv->ops->probe(c);
		if (ret) {
			printf("WDT%u: %s probe failed (%d)\n",
			       id, d->drv->name, ret);
			free(c->priv);
			c->priv = NULL;
			return NULL;
		}
	}

	c->probed = true;
	return c;
}

int ax_wdt_list(void)
{
	const struct ax_wdt_desc *d =
		ll_entry_start(struct ax_wdt_desc, ax_wdt_desc);
	int i, n = ll_entry_count(struct ax_wdt_desc, ax_wdt_desc);

	for (i = 0; i < n; i++, d++)
		printf("WDT%u  %-10s base=0x%llx  %s\n", d->id, d->drv->name,
		       (unsigned long long)d->base,
		       d->id < AX_WDT_MAX && ax_wdt_ctrls[d->id].probed ?
		       "probed" : "-");
	return 0;
}

#define AX_WDT_MPIDR_AFF0_MASK	0xff

uint ax_wdt_core_id(void)
{
	u64 mpidr;

	asm volatile("mrs %0, mpidr_el1" : "=r"(mpidr));

	return mpidr & AX_WDT_MPIDR_AFF0_MASK;
}

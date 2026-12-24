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
#include "ax_adc.h"

static struct ax_adc_ctrl ax_adc_ctrls[AX_ADC_MAX];

static const struct ax_adc_desc *ax_adc_find_desc(uint id)
{
	const struct ax_adc_desc *d =
		ll_entry_start(struct ax_adc_desc, ax_adc_desc);
	int i, n = ll_entry_count(struct ax_adc_desc, ax_adc_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

struct ax_adc_ctrl *ax_adc_get(uint id)
{
	const struct ax_adc_desc *d;
	struct ax_adc_ctrl *c;
	int ret;

	if (id >= AX_ADC_MAX)
		return NULL;

	c = &ax_adc_ctrls[id];
	if (c->probed)
		return c;

	d = ax_adc_find_desc(id);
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
			printf("ADC%u: %s probe failed (%d)\n",
			       id, d->drv->name, ret);
			free(c->priv);
			c->priv = NULL;
			return NULL;
		}
	}

	c->probed = true;
	return c;
}

int ax_adc_list(void)
{
	const struct ax_adc_desc *d =
		ll_entry_start(struct ax_adc_desc, ax_adc_desc);
	int i, n = ll_entry_count(struct ax_adc_desc, ax_adc_desc);

	for (i = 0; i < n; i++, d++)
		printf("ADC%u  %-10s base=0x%llx  %s\n", d->id, d->drv->name,
		       (unsigned long long)d->base,
		       d->id < AX_ADC_MAX && ax_adc_ctrls[d->id].probed ?
		       "probed" : "-");
	return 0;
}

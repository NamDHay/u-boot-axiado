// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>

#include <malloc.h>
#include <mapmem.h>
#include <asm/io.h>

#include "ax_pinmux.h"
#include "ax_i3c.h"

static struct ax_i3c_ctrl ax_i3c_ctrls[AX_I3C_MAX];

static const struct ax_i3c_desc *ax_i3c_find_desc(uint id)
{
	const struct ax_i3c_desc *d =
		ll_entry_start(struct ax_i3c_desc, ax_i3c_desc);
	int i, n = ll_entry_count(struct ax_i3c_desc, ax_i3c_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

struct ax_i3c_ctrl *ax_i3c_get(uint id)
{
	const struct ax_i3c_desc *d;
	struct ax_i3c_ctrl *c;
	int ret;

	if (id >= AX_I3C_MAX)
		return NULL;

	c = &ax_i3c_ctrls[id];
	if (c->probed)
		return c;

	d = ax_i3c_find_desc(id);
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
			printf("I3C%u: %s probe failed (%d)\n",
			       id, d->drv->name, ret);
			free(c->priv);
			c->priv = NULL;
			return NULL;
		}
	}

	c->probed = true;
	return c;
}

int ax_i3c_list(void)
{
	const struct ax_i3c_desc *d =
		ll_entry_start(struct ax_i3c_desc, ax_i3c_desc);
	int i, n = ll_entry_count(struct ax_i3c_desc, ax_i3c_desc);

	for (i = 0; i < n; i++, d++)
		printf("I3C%u  %-10s base=0x%llx  %s\n", d->id, d->drv->name,
		       (unsigned long long)d->base,
		       d->id < AX_I3C_MAX && ax_i3c_ctrls[d->id].probed ?
		       "probed" : "-");
	return 0;
}


static struct ax_i3c_bus i3c_bus[AX_I3C_MAX_BUS];
static bool i3c_bus_valid[AX_I3C_MAX_BUS];

struct ax_i3c_bus *ax_i3c_get_bus(uint id)
{
    struct ax_i3c_bus *bus;

    if (id >= AX_I3C_MAX_BUS)
        return NULL;

    bus = &i3c_bus[id];
    if (!i3c_bus_valid[id]) {
        bus->id = id;
        bus->mode = I3C_BUS_MODE_MIXED_SLOW;
        i3c_bus_valid[id] = true;
    }

    return bus;
}

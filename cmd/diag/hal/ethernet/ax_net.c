// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <malloc.h>
#include <mapmem.h>
#include <stdio.h>
#include <rand.h>
#include <time.h>
#include <asm/io.h>

#include "ax_pinmux.h"
#include "ax_net.h"

static struct ax_eth_ctrl ax_eth_ctrls[AX_ETH_MAX];

const struct ax_eth_desc *ax_eth_find_desc(uint id)
{
	const struct ax_eth_desc *d =
		ll_entry_start(struct ax_eth_desc, ax_eth_desc);
	int i, n = ll_entry_count(struct ax_eth_desc, ax_eth_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

/* global port -> its controller desc and the port index inside it */
static const struct ax_eth_desc *ax_eth_port_desc(uint port, uint *local)
{
	const struct ax_eth_desc *d;
	uint id;

	for (id = 0; id < AX_ETH_MAX; id++) {
		d = ax_eth_find_desc(id);
		if (!d)
			continue;
		if (port < d->nports) {
			*local = port;
			return d;
		}
		port -= d->nports;
	}
	return NULL;
}

struct ax_eth_ctrl *ax_eth_ctrl_get(uint id)
{
	const struct ax_eth_desc *d;
	struct ax_eth_ctrl *c;
	uint i;

	if (id >= AX_ETH_MAX)
		return NULL;

	c = &ax_eth_ctrls[id];
	if (c->probed)
		return c;

	d = ax_eth_find_desc(id);
	if (!d || !d->drv || !d->drv->ops || !d->nports)
		return NULL;

	c->desc = d;
	c->base = map_sysmem(d->base, 0);
	c->phy = d->phy ? map_sysmem(d->phy, 0) : NULL;
	c->priv = d->drv->priv_size ? calloc(1, d->drv->priv_size) : NULL;
	c->ports = calloc(d->nports, sizeof(*c->ports));
	if (!c->ports || (d->drv->priv_size && !c->priv))
		goto err;

	for (i = 0; i < d->nports; i++) {
		c->ports[i].ops = d->drv->ops;
		c->ports[i].ctrl = c;
		c->ports[i].port = i;
	}

	if (d->pinmux)
		ax_pinmux_set_state(d->pinmux);

	if (d->drv->ops->probe && d->drv->ops->probe(c))
		goto err;

	c->probed = true;
	return c;
err:
	free(c->priv);
	free(c->ports);
	c->priv = NULL;
	c->ports = NULL;
	return NULL;
}

struct net_dev *ax_eth_port_get(uint port)
{
	const struct ax_eth_desc *d;
	struct ax_eth_ctrl *c;
	uint local;

	d = ax_eth_port_desc(port, &local);
	if (!d)
		return NULL;

	c = ax_eth_ctrl_get(d->id);
	return c ? &c->ports[local] : NULL;
}

int ax_eth_bind(struct net_dev *dev, uint port)
{
	const struct ax_eth_desc *d;
	uint local;

	d = ax_eth_port_desc(port, &local);
	if (!d || !d->drv || !d->drv->ops)
		return -ENODEV;

	dev->ops = d->drv->ops;
	return 0;
}

int ax_eth_list(void)
{
	const struct ax_eth_desc *d =
		ll_entry_start(struct ax_eth_desc, ax_eth_desc);
	int i, n = ll_entry_count(struct ax_eth_desc, ax_eth_desc);

	for (i = 0; i < n; i++, d++)
		printf("ETH%u  %-10s base=0x%llx  ports=%u  %s\n", d->id,
		       d->drv->name, (unsigned long long)d->base, d->nports,
		       d->id < AX_ETH_MAX && ax_eth_ctrls[d->id].probed ?
		       "probed" : "-");
	return 0;
}

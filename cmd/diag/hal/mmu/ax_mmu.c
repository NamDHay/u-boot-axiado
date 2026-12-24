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
#include "ax_mmu.h"

static struct ax_mmu_ctrl ax_mmu_ctrls[AX_MMU_MAX];

static const struct ax_mmu_desc *ax_mmu_find_desc(uint id)
{
	const struct ax_mmu_desc *d =
		ll_entry_start(struct ax_mmu_desc, ax_mmu_desc);
	int i, n = ll_entry_count(struct ax_mmu_desc, ax_mmu_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

struct ax_mmu_ctrl *ax_mmu_get(uint id)
{
	const struct ax_mmu_desc *d;
	struct ax_mmu_ctrl *c;
	int ret;

	if (id >= AX_MMU_MAX)
		return NULL;

	c = &ax_mmu_ctrls[id];
	if (c->probed)
		return c;

	d = ax_mmu_find_desc(id);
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
			printf("MMU%u: %s probe failed (%d)\n",
			       id, d->drv->name, ret);
			free(c->priv);
			c->priv = NULL;
			return NULL;
		}
	}

	c->probed = true;
	return c;
}

int ax_mmu_list(void)
{
	const struct ax_mmu_desc *d =
		ll_entry_start(struct ax_mmu_desc, ax_mmu_desc);
	int i, n = ll_entry_count(struct ax_mmu_desc, ax_mmu_desc);

	for (i = 0; i < n; i++, d++)
		printf("MMU%u  %-10s base=0x%llx  %s\n", d->id, d->drv->name,
		       (unsigned long long)d->base,
		       d->id < AX_MMU_MAX && ax_mmu_ctrls[d->id].probed ?
		       "probed" : "-");
	return 0;
}

int ax_mmu_count(void)
{
	return ll_entry_count(struct ax_mmu_desc, ax_mmu_desc);
}

const char *ax_mmu_name(uint id)
{
	const struct ax_mmu_desc *d = ax_mmu_find_desc(id);

	return d ? d->name : NULL;
}

/* -ENODEV when the client's SMMU is not in the SoC map */
int ax_mmu_client(uint idx, struct ax_mmu_client *client)
{
	const struct ax_mmu_client_desc *cd =
		ll_entry_start(struct ax_mmu_client_desc, ax_mmu_client_desc);
	int i, n = ll_entry_count(struct ax_mmu_client_desc, ax_mmu_client_desc);
	const struct ax_mmu_desc *d =
		ll_entry_start(struct ax_mmu_desc, ax_mmu_desc);
	int j, m = ll_entry_count(struct ax_mmu_desc, ax_mmu_desc);

	for (i = 0; i < n; i++, cd++) {
		if (cd->idx != idx)
			continue;

		client->name = cd->name;
		client->sid = cd->sid;
		for (j = 0; j < m; j++)
			if (d[j].base == cd->smmu_base) {
				client->smmu = d[j].id;
				return 0;
			}
		return -ENODEV;
	}

	return -ENOENT;
}

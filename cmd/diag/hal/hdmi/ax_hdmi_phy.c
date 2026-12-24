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
#include "ax_hdmi_phy.h"

static struct ax_hdmi_phy_ctrl ax_hdmi_phy_ctrls[AX_HDMI_PHY_MAX];

static const struct ax_hdmi_phy_desc *ax_hdmi_phy_find_desc(uint id)
{
	const struct ax_hdmi_phy_desc *d =
		ll_entry_start(struct ax_hdmi_phy_desc, ax_hdmi_phy_desc);
	int i, n = ll_entry_count(struct ax_hdmi_phy_desc, ax_hdmi_phy_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

struct ax_hdmi_phy_ctrl *ax_hdmi_phy_get(uint id)
{
	const struct ax_hdmi_phy_desc *d;
	struct ax_hdmi_phy_ctrl *c;
	int ret;

	if (id >= AX_HDMI_PHY_MAX)
		return NULL;

	c = &ax_hdmi_phy_ctrls[id];
	if (c->probed)
		return c;

	d = ax_hdmi_phy_find_desc(id);
	if (!d || !d->drv || !d->drv->ops)
		return NULL;

	c->desc = d;
	c->base = map_sysmem(d->base, 0);
	c->base2 = d->base2 ? map_sysmem(d->base2, 0) : NULL;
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
			printf("HDMI_PHY%u: %s probe failed (%d)\n",
			       id, d->drv->name, ret);
			free(c->priv);
			c->priv = NULL;
			return NULL;
		}
	}

	c->probed = true;
	return c;
}

int ax_hdmi_phy_list(void)
{
	const struct ax_hdmi_phy_desc *d =
		ll_entry_start(struct ax_hdmi_phy_desc, ax_hdmi_phy_desc);
	int i, n = ll_entry_count(struct ax_hdmi_phy_desc, ax_hdmi_phy_desc);

	for (i = 0; i < n; i++, d++)
		printf("HDMI_PHY%u  %-10s base=0x%llx  %s\n", d->id, d->drv->name,
		       (unsigned long long)d->base,
		       d->id < AX_HDMI_PHY_MAX && ax_hdmi_phy_ctrls[d->id].probed ?
		       "probed" : "-");
	return 0;
}

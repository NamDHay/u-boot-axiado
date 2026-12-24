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
#include "ax_i2c.h"
#include "ax_i3c.h"

static struct ax_i2c_ctrl ax_i2c_ctrls[AX_I2C_MAX];

static const struct ax_i2c_desc *ax_i2c_find_desc(uint id)
{
	const struct ax_i2c_desc *d =
		ll_entry_start(struct ax_i2c_desc, ax_i2c_desc);
	int i, n = ll_entry_count(struct ax_i2c_desc, ax_i2c_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

struct ax_i2c_ctrl *ax_i2c_get(uint id)
{
	const struct ax_i2c_desc *d;
	struct ax_i2c_ctrl *c;
	int ret;

	if (id >= AX_I2C_MAX)
		return NULL;

	c = &ax_i2c_ctrls[id];
	if (c->probed)
		return c;

	d = ax_i2c_find_desc(id);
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
			printf("I2C%u: %s probe failed (%d)\n",
			       id, d->drv->name, ret);
			free(c->priv);
			c->priv = NULL;
			return NULL;
		}
	}

	c->probed = true;
	return c;
}

int ax_i2c_list(void)
{
	const struct ax_i2c_desc *d =
		ll_entry_start(struct ax_i2c_desc, ax_i2c_desc);
	int i, n = ll_entry_count(struct ax_i2c_desc, ax_i2c_desc);

	for (i = 0; i < n; i++, d++)
		printf("I2C%u  %-10s base=0x%llx  %s\n", d->id, d->drv->name,
		       (unsigned long long)d->base,
		       d->id < AX_I2C_MAX && ax_i2c_ctrls[d->id].probed ?
		       "probed" : "-");
	return 0;
}

int ax_i2c_client_init(const struct ax_i2c_client *client)
{
    struct ax_i3c_bus *bus;
    int ret;

    if (!client)
        return -AX_I2C_ERR_INVALID_PARAM;

    switch (client->type) {
    case AX_CLIENT_BUS_I2C:
        return ax_i2c_set_bus_speed(client->bus, client->speed_hz ?
                                    client->speed_hz : AX_I2C_DEFAULT_SPEED_HZ);
    case AX_CLIENT_BUS_I3C:
        bus = ax_i3c_get_bus(client->bus);
        ret = ax_i3c_bus_init(bus);
        if (ret)
            return ret;
        return ax_i3c_attach_dev(bus, client->addr, client->i3c_slot ?
                                 client->i3c_slot : AX_I3C_DEFAULT_SLOT);
    default:
        return -AX_I2C_ERR_INVALID_PARAM;
    }
}

int ax_i2c_client_read(const struct ax_i2c_client *client, uint reg, uint len, u8 *buf)
{
    if (!client)
        return -AX_I2C_ERR_INVALID_PARAM;

    switch (client->type) {
    case AX_CLIENT_BUS_I2C:
        return ax_i2c_read(client, reg, len, buf);
    case AX_CLIENT_BUS_I3C:
        return ax_i3c_read(ax_i3c_get_bus(client->bus), client->addr, reg, len, buf);
    default:
        return -AX_I2C_ERR_INVALID_PARAM;
    }
}

int ax_i2c_client_write(const struct ax_i2c_client *client, uint reg, uint len, u8 *buf)
{
    if (!client)
        return -AX_I2C_ERR_INVALID_PARAM;

    switch (client->type) {
    case AX_CLIENT_BUS_I2C:
        return ax_i2c_write(client, reg, len, buf);
    case AX_CLIENT_BUS_I3C:
        return ax_i3c_write(ax_i3c_get_bus(client->bus), client->addr, reg, len, buf);
    default:
        return -AX_I2C_ERR_INVALID_PARAM;
    }
}

const char *ax_i2c_client_err_str(const struct ax_i2c_client *client, int err)
{
    if (client && client->type == AX_CLIENT_BUS_I3C)
        return ax_i3c_err_str(err);

    return ax_i2c_err_str(err);
}

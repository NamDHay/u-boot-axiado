// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>

#include "ax_i2c.h"
#include "ax_i3c.h"

__weak struct ax_i2c_ops i2c;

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

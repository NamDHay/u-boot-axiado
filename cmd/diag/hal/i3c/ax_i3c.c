// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>

#include "ax_i3c.h"

__weak struct ax_i3c_ops i3c;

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

// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <mapmem.h>
#include <asm/io.h>

#include "ax_usb_dev.h"

static const struct ax_usb_dev_desc *ax_usb_dev_find_desc(uint id)
{
	const struct ax_usb_dev_desc *d =
		ll_entry_start(struct ax_usb_dev_desc, ax_usb_dev_desc);
	int i, n = ll_entry_count(struct ax_usb_dev_desc, ax_usb_dev_desc);

	for (i = 0; i < n; i++, d++)
		if (d->id == id)
			return d;
	return NULL;
}

struct ax_usb_dev *ax_usb_dev_create(uint id, phys_addr_t base,
				     enum usb_device_speed speed)
{
	const struct ax_usb_dev_desc *d = ax_usb_dev_find_desc(id);
	struct ax_usb_dev *udev;

	if (!d || !d->drv || !d->drv->create)
		return NULL;

	if (!base)
		base = d->base;
	if (!base)
		return NULL;
	if (speed == USB_SPEED_UNKNOWN)
		speed = d->max_speed;

	udev = d->drv->create(map_physmem(base, d->drv->reg_size, MAP_NOCACHE),
			      speed);
	if (udev)
		udev->drv = d->drv;
	return udev;
}

void ax_usb_dev_destroy(struct ax_usb_dev *udev)
{
	if (udev && udev->drv && udev->drv->destroy)
		udev->drv->destroy(udev);
}

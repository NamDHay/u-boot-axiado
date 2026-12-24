/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __LTPI_H
#define __LTPI_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#include "ax_gpio.h"

struct ax_ltpi_data_req {
	uint64_t addr;
	uint32_t len;
	uint32_t flags;
	void *buf;
};

#define AX_LTPI_MAX	1

struct ax_ltpi_ctrl;
struct ax_ltpi_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_ltpi_driver {
	const char *name;
	const struct ax_ltpi_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_ltpi_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_ltpi_driver *drv;
};

/* Runtime instance */
struct ax_ltpi_ctrl {
	const struct ax_ltpi_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_LTPI_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_ltpi_desc, ltpi_##_id, ax_ltpi_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_ltpi_ctrl *ax_ltpi_get(uint id);	/* NULL: no controller/driver */
int ax_ltpi_list(void);				/* print id -> driver map */

#define AX_LTPI_CALL(id, op, ...)					\
({								\
	struct ax_ltpi_ctrl *__c = ax_ltpi_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_ltpi_ops {
	int (*probe)(struct ax_ltpi_ctrl *c);	/* once, on first use; optional */
	int (*init)(struct ax_ltpi_ctrl *c);
	int (*reset)(struct ax_ltpi_ctrl *c);
	int (*check_link)(struct ax_ltpi_ctrl *c, u32 timeout);

	/* GPIO */
	int (*gpio_set_value)(struct ax_ltpi_ctrl *c, unsigned pin, unsigned value);
	int (*gpio_get_value)(struct ax_ltpi_ctrl *c, unsigned pin);

	/* I2C */
	int (*i2c_request)(struct ax_ltpi_ctrl *c, u32 port);

	/* UART */
	int (*uart_request)(struct ax_ltpi_ctrl *c, u32 port);

	/* OEM */
	int (*oem_send)(struct ax_ltpi_ctrl *c, const void *buf, uint32_t len);
	int (*oem_recv)(struct ax_ltpi_ctrl *c, void *buf, uint32_t len);

	/* Data Channel */
	int (*data_read)(struct ax_ltpi_ctrl *c, struct ax_ltpi_data_req *req);
	int (*data_write)(struct ax_ltpi_ctrl *c, struct ax_ltpi_data_req *req);
};

/* One LTPI link on the SoC */
#define AX_LTPI_ID	0

static inline int ax_ltpi_init(void)
{ return AX_LTPI_CALL(AX_LTPI_ID, init); }

static inline void ax_ltpi_reset(void)
{ AX_LTPI_CALL(AX_LTPI_ID, reset); }

static inline int ax_ltpi_check_link(u32 timeout)
{ return AX_LTPI_CALL(AX_LTPI_ID, check_link, timeout); }

static inline int ax_ltpi_gpio_set_value(unsigned pin, unsigned value)
{ return AX_LTPI_CALL(AX_LTPI_ID, gpio_set_value, pin, value); }

static inline int ax_ltpi_gpio_get_value(unsigned pin)
{ return AX_LTPI_CALL(AX_LTPI_ID, gpio_get_value, pin); }

static inline int ax_ltpi_i2c_request(u32 port)
{ return AX_LTPI_CALL(AX_LTPI_ID, i2c_request, port); }

static inline int ax_ltpi_uart_request(u32 port)
{ return AX_LTPI_CALL(AX_LTPI_ID, uart_request, port); }

#endif /* __LTPI_H */

/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_SPI_H
#define __AX_SPI_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_SPI_MAX	8

struct ax_spi_ctrl;
struct ax_spi_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_spi_driver {
	const char *name;
	const struct ax_spi_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_spi_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_spi_driver *drv;
};

/* Runtime instance */
struct ax_spi_ctrl {
	const struct ax_spi_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_SPI_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_spi_desc, spi_##_id, ax_spi_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_spi_ctrl *ax_spi_get(uint id);	/* NULL: no controller/driver */
int ax_spi_list(void);				/* print id -> driver map */

#define AX_SPI_CALL(id, op, ...)					\
({								\
	struct ax_spi_ctrl *__c = ax_spi_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

/* SPI mode numbers (was SPI_MODE_x: clashed with <spi.h>) */
enum ax_spi_mode {
	AX_SPI_MODE_0 = 0,	/* CPOL = 0, CPHA = 0 */
	AX_SPI_MODE_1,		/* CPOL = 0, CPHA = 1 */
	AX_SPI_MODE_2,		/* CPOL = 1, CPHA = 0 */
	AX_SPI_MODE_3,		/* CPOL = 1, CPHA = 1 */
	AX_SPI_MODE_INVALID
};

struct ax_spi_ops {
	int (*probe)(struct ax_spi_ctrl *c);		/* once, on first use; optional */
	int (*init)(struct ax_spi_ctrl *c);
	int (*set_speed)(struct ax_spi_ctrl *c, uint hz);
	int (*set_cs)(struct ax_spi_ctrl *c, uint cs);
	int (*set_mode)(struct ax_spi_ctrl *c, uint mode);
	int (*xfer)(struct ax_spi_ctrl *c, unsigned int txlen, const void *dout,
		    unsigned int rx_len, void *din);
};

static inline int ax_spi_init(unsigned int bus)
{ return AX_SPI_CALL(bus, init); }
static inline int ax_spi_set_speed(unsigned int bus, uint hz)
{ return AX_SPI_CALL(bus, set_speed, hz); }
static inline int ax_spi_set_cs(unsigned int bus, uint cs)
{ return AX_SPI_CALL(bus, set_cs, cs); }
static inline int ax_spi_set_mode(unsigned int bus, uint mode)
{ return AX_SPI_CALL(bus, set_mode, mode); }
static inline int ax_spi_xfer(unsigned int bus, unsigned int tx_len, const void *dout,
			      unsigned int rx_len, void *din)
{ return AX_SPI_CALL(bus, xfer, tx_len, dout, rx_len, din); }

#endif /* __AX_SPI_H */

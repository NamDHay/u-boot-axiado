/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_UART_H
#define __AX_UART_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_UART_MAX	9

struct ax_uart_ctrl;
struct ax_uart_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_uart_driver {
	const char *name;
	const struct ax_uart_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_uart_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_uart_driver *drv;
};

/* Runtime instance */
struct ax_uart_ctrl {
	const struct ax_uart_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_UART_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_uart_desc, uart_##_id, ax_uart_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_uart_ctrl *ax_uart_get(uint id);	/* NULL: no controller/driver */
int ax_uart_list(void);				/* print id -> driver map */

#define AX_UART_CALL(id, op, ...)					\
({								\
	struct ax_uart_ctrl *__c = ax_uart_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_uart_ops {
	int (*probe)(struct ax_uart_ctrl *c);		/* once, on first use; optional */
	int (*init)(struct ax_uart_ctrl *c);
	void (*exit)(struct ax_uart_ctrl *c);

	int (*setbaud)(struct ax_uart_ctrl *c, int baud);
	int (*setconfig)(struct ax_uart_ctrl *c, uint serial_config);
	int (*getconfig)(struct ax_uart_ctrl *c, uint *serial_config);
	int (*getc)(struct ax_uart_ctrl *c);
	int (*putc)(struct ax_uart_ctrl *c, const char ch);
	int (*puts)(struct ax_uart_ctrl *c, const char *s, size_t len);
	int (*clear)(struct ax_uart_ctrl *c);
	int (*loop)(struct ax_uart_ctrl *c, int on);
};

static inline int ax_uart_init(unsigned instance)
{ return AX_UART_CALL(instance, init); }

static inline void ax_uart_exit(unsigned instance)
{
	struct ax_uart_ctrl *c = ax_uart_get(instance);

	if (c && c->desc->drv->ops->exit)
		c->desc->drv->ops->exit(c);
}

static inline int ax_uart_setbaud(unsigned instance, int baud)
{ return AX_UART_CALL(instance, setbaud, baud); }
static inline int ax_uart_setconfig(unsigned instance, uint serial_config)
{ return AX_UART_CALL(instance, setconfig, serial_config); }
static inline int ax_uart_getconfig(unsigned instance, uint *serial_config)
{ return AX_UART_CALL(instance, getconfig, serial_config); }
static inline int ax_uart_getc(unsigned instance)
{ return AX_UART_CALL(instance, getc); }
static inline int ax_uart_putc(unsigned instance, const char c)
{ return AX_UART_CALL(instance, putc, c); }
static inline int ax_uart_puts(unsigned instance, const char *s, size_t len)
{ return AX_UART_CALL(instance, puts, s, len); }
static inline int ax_uart_clear(unsigned instance)
{ return AX_UART_CALL(instance, clear); }
static inline int ax_uart_loop(unsigned instance, int on)
{ return AX_UART_CALL(instance, loop, on); }

#endif /* __AX_UART_H */

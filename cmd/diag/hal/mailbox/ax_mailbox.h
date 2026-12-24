/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_MBOX_H
#define __AX_MBOX_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_MBOX_MAX	1

struct ax_mbox_ctrl;
struct ax_mbox_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_mbox_driver {
	const char *name;
	const struct ax_mbox_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_mbox_desc {
	uint id;
	phys_addr_t base;				/* TX mailbox */
	phys_addr_t base2;				/* RX mailbox */
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_mbox_driver *drv;
};

/* Runtime instance */
struct ax_mbox_ctrl {
	const struct ax_mbox_desc *desc;
	void __iomem *base;
	void __iomem *base2;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_MBOX_DESC(_id, _base, _base2, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_mbox_desc, mbox_##_id, ax_mbox_desc) = {	\
		.id = (_id), .base = (_base), .base2 = (_base2),	\
		.irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_mbox_ctrl *ax_mbox_get(uint id);	/* NULL: no controller/driver */
int ax_mbox_list(void);				/* print id -> driver map */

#define AX_MBOX_CALL(id, op, ...)					\
({								\
	struct ax_mbox_ctrl *__c = ax_mbox_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_mbox_ops {
	int (*probe)(struct ax_mbox_ctrl *c);		/* once, on first use; optional */
	int (*request)(struct ax_mbox_ctrl *c);
	int (*free)(struct ax_mbox_ctrl *c);
	int (*startup)(struct ax_mbox_ctrl *c, uint chan);
	int (*shutdown)(struct ax_mbox_ctrl *c, uint chan);
	int (*send)(struct ax_mbox_ctrl *c, uint chan, const void *data);
	int (*recv)(struct ax_mbox_ctrl *c, uint chan, void *data, ulong timeout);
};

/* One TX/RX mailbox pair per SoC */
#define AX_MBOX_ID	0

static inline int ax_mbox_request(void)
{ return AX_MBOX_CALL(AX_MBOX_ID, request); }
static inline int ax_mbox_free(void)
{ return AX_MBOX_CALL(AX_MBOX_ID, free); }
static inline int ax_mbox_startup(uint chan)
{ return AX_MBOX_CALL(AX_MBOX_ID, startup, chan); }
static inline int ax_mbox_shutdown(uint chan)
{ return AX_MBOX_CALL(AX_MBOX_ID, shutdown, chan); }
static inline int ax_mbox_send(uint chan, const void *data)
{ return AX_MBOX_CALL(AX_MBOX_ID, send, chan, data); }
static inline int ax_mbox_recv(uint chan, void *data, ulong timeout)
{ return AX_MBOX_CALL(AX_MBOX_ID, recv, chan, data, timeout); }

#endif /* __AX_MBOX_H */

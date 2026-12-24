/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_TPM_H
#define __AX_TPM_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

#define AX_TPM_MAX	2

struct ax_tpm_ctrl;
struct ax_tpm_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_tpm_driver {
	const char *name;
	const struct ax_tpm_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_tpm_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_tpm_driver *drv;
};

/* Runtime instance */
struct ax_tpm_ctrl {
	const struct ax_tpm_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_TPM_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_tpm_desc, tpm_##_id, ax_tpm_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_tpm_ctrl *ax_tpm_get(uint id);	/* NULL: no controller/driver */
int ax_tpm_list(void);				/* print id -> driver map */

#define AX_TPM_CALL(id, op, ...)					\
({								\
	struct ax_tpm_ctrl *__c = ax_tpm_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_tpm_ops {
	int (*probe)(struct ax_tpm_ctrl *c);		/* once, on first use; optional */
	int (*open)(struct ax_tpm_ctrl *c);
	int (*close)(struct ax_tpm_ctrl *c);
	int (*send)(struct ax_tpm_ctrl *c, const void *data, size_t len);
	int (*recv)(struct ax_tpm_ctrl *c, void *data, size_t len);
};

/* @chan is the TPM instance id */
static inline int ax_tpm_open(uint chan)
{ return AX_TPM_CALL(chan, open); }
static inline int ax_tpm_close(uint chan)
{ return AX_TPM_CALL(chan, close); }
static inline int ax_tpm_send(uint chan, const void *data, size_t len)
{ return AX_TPM_CALL(chan, send, data, len); }
static inline int ax_tpm_recv(uint chan, void *data, size_t len)
{ return AX_TPM_CALL(chan, recv, data, len); }

#endif /* __AX_TPM_H */

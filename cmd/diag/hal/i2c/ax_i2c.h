// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_I2C_H
#define __AX_I2C_H

#include <linker_lists.h>
#include <stdbool.h>

#include <linux/errno.h>
#include <linux/types.h>

/* Bus speed used when ax_i2c_client.speed_hz is 0 */
#define AX_I2C_DEFAULT_SPEED_HZ	100000

enum AX_I2C_ERR {
    AX_I2C_ERR_NONE          = 0x00,
    AX_I2C_ERR_INIT          = 0x01,
    AX_I2C_ERR_TIMEOUT       = 0x02,
    AX_I2C_ERR_NACK          = 0x03,
    AX_I2C_ERR_ARB_LOST      = 0x04,
    AX_I2C_ERR_BUS_BUSY      = 0x05,
    AX_I2C_ERR_BUS_STUCK     = 0x06,
    AX_I2C_ERR_DATA_MISMATCH = 0x07,
    AX_I2C_ERR_INVALID_PARAM = 0x08,
    AX_I2C_ERR_FIFO          = 0x09,
    AX_I2C_ERR_STOP          = 0x0A,
};

/*
 * HAL ops return 0 on success or a negative AX_I2C_ERR code (-AX_I2C_ERR_x).
 * The wrappers below return -ENOSYS when the op is not provided.
 */
static inline const char *ax_i2c_err_str(int err)
{
	switch (err < 0 ? -err : err) {
	case AX_I2C_ERR_NONE:		return "OK";
	case AX_I2C_ERR_INIT:		return "init failed";
	case AX_I2C_ERR_TIMEOUT:	return "timeout";
	case AX_I2C_ERR_NACK:		return "NACK";
	case AX_I2C_ERR_ARB_LOST:	return "arbitration lost";
	case AX_I2C_ERR_BUS_BUSY:	return "bus busy";
	case AX_I2C_ERR_BUS_STUCK:	return "bus stuck";
	case AX_I2C_ERR_DATA_MISMATCH:	return "data mismatch";
	case AX_I2C_ERR_INVALID_PARAM:	return "invalid parameter";
	case AX_I2C_ERR_FIFO:		return "FIFO error";
	case AX_I2C_ERR_STOP:		return "stop error";
	default:
		return err == -ENOSYS ? "not supported" : "unknown error";
	}
}

enum ax_i2c_client_bus {
    AX_CLIENT_BUS_I2C,
    AX_CLIENT_BUS_I3C,
};

/*
 * A device at a 7-bit address, reached through an I2C controller or as a
 * legacy I2C device behind an I3C controller.
 */
struct ax_i2c_client {
    enum ax_i2c_client_bus type;
    u8  bus;            /* controller index for the ax_i2c / ax_i3c HAL */
    u32 speed_hz;       /* I2C bus speed, 0 = AX_I2C_DEFAULT_SPEED_HZ (I2C only) */
    u8  addr;           /* 7-bit device address */
    u8  i3c_slot;       /* I3C device slot, 0 = AX_I3C_DEFAULT_SLOT (I3C only) */
    void *priv;
};


#define AX_I2C_MAX	33

struct ax_i2c_ctrl;
struct ax_i2c_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_i2c_driver {
	const char *name;
	const struct ax_i2c_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_i2c_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_i2c_driver *drv;
};

/* Runtime instance */
struct ax_i2c_ctrl {
	const struct ax_i2c_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_I2C_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_i2c_desc, i2c_##_id, ax_i2c_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_i2c_ctrl *ax_i2c_get(uint id);	/* NULL: no controller/driver */
int ax_i2c_list(void);				/* print id -> driver map */

#define AX_I2C_CALL(id, op, ...)					\
({								\
	struct ax_i2c_ctrl *__c = ax_i2c_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

/* The ops only serve AX_CLIENT_BUS_I2C clients */
struct ax_i2c_ops {
    int (*probe)(struct ax_i2c_ctrl *c);		/* once, on first use; optional */
    int (*set_bus_speed)(struct ax_i2c_ctrl *c, unsigned int speed);
    int (*read)(struct ax_i2c_ctrl *c, const struct ax_i2c_client *client, uint reg, uint len, u8 *buf);
    int (*write)(struct ax_i2c_ctrl *c, const struct ax_i2c_client *client, uint reg, uint len, u8 *buf);
};

static inline int ax_i2c_set_bus_speed(uint bus, unsigned int speed)
{ return AX_I2C_CALL(bus, set_bus_speed, speed); }

static inline int ax_i2c_read(const struct ax_i2c_client *client, uint reg, uint len, u8 *buf)
{
    if (!client || client->type != AX_CLIENT_BUS_I2C)
        return -AX_I2C_ERR_INVALID_PARAM;

    return AX_I2C_CALL(client->bus, read, client, reg, len, buf);
}

static inline int ax_i2c_write(const struct ax_i2c_client *client, uint reg, uint len, u8 *buf)
{
    if (!client || client->type != AX_CLIENT_BUS_I2C)
        return -AX_I2C_ERR_INVALID_PARAM;

    return AX_I2C_CALL(client->bus, write, client, reg, len, buf);
}

/*
 * Bus-independent access: these route to the ax_i2c or the ax_i3c HAL by
 * client->type. They return that HAL's error code (-AX_I2C_ERR_x or
 * -AX_I3C_ERR_x), so print it with ax_i2c_client_err_str().
 */

/* I2C: set the bus speed. I3C: init the bus and attach the device slot. */
int ax_i2c_client_init(const struct ax_i2c_client *client);
int ax_i2c_client_read(const struct ax_i2c_client *client, uint reg, uint len, u8 *buf);
int ax_i2c_client_write(const struct ax_i2c_client *client, uint reg, uint len, u8 *buf);
const char *ax_i2c_client_err_str(const struct ax_i2c_client *client, int err);

#endif /* __I2C_H */

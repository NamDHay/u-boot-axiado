// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_I3C_H
#define __AX_I3C_H

#include <linker_lists.h>
#include <stdbool.h>

#include <linux/bitops.h>
#include <linux/errno.h>
#include <linux/types.h>

#define I3C_BUS_MAX_DEVS		11

/* Number of entries in the bus table behind ax_i3c_get_bus() */
#define AX_I3C_MAX_BUS			33
/* Device slot used when a caller does not pick one */
#define AX_I3C_DEFAULT_SLOT		I3C_BUS_MAX_DEVS

#ifndef I2C_MAX_ADDR
#define I2C_MAX_ADDR			GENMASK(6, 0)
#endif

#define I3C_BUS_MAX_I3C_SCL_RATE	12900000
#define I3C_BUS_TYP_I3C_SCL_RATE	12500000
#define I3C_BUS_I2C_FM_PLUS_SCL_RATE	1000000
#define I3C_BUS_I2C_FM_SCL_RATE		400000
#define I3C_BUS_TLOW_OD_MIN_NS		200

enum AX_I3C_ERR {
    AX_I3C_ERR_NONE          = 0x00,
    AX_I3C_ERR_INIT          = 0x01,
    AX_I3C_ERR_TIMEOUT       = 0x02,
    AX_I3C_ERR_NACK          = 0x03,
    AX_I3C_ERR_ARB_LOST      = 0x04,
    AX_I3C_ERR_DAA           = 0x05,
    AX_I3C_ERR_CCC           = 0x06,
    AX_I3C_ERR_IBI           = 0x07,
    AX_I3C_ERR_HOT_JOIN      = 0x08,
    AX_I3C_ERR_PARITY        = 0x09,
    AX_I3C_ERR_CRC           = 0x0A,
    AX_I3C_ERR_BUS           = 0x0B,
    AX_I3C_ERR_FIFO          = 0x0C,
    AX_I3C_ERR_DATA_MISMATCH = 0x0D,
    AX_I3C_ERR_INVALID_PARAM = 0x0E,
};

/*
 * HAL ops return 0 on success or a negative AX_I3C_ERR code (-AX_I3C_ERR_x).
 * The wrappers below return -ENOSYS when the op is not provided.
 */
static inline const char *ax_i3c_err_str(int err)
{
	switch (err < 0 ? -err : err) {
	case AX_I3C_ERR_NONE:		return "OK";
	case AX_I3C_ERR_INIT:		return "init failed";
	case AX_I3C_ERR_TIMEOUT:	return "timeout";
	case AX_I3C_ERR_NACK:		return "NACK";
	case AX_I3C_ERR_ARB_LOST:	return "arbitration lost";
	case AX_I3C_ERR_DAA:		return "DAA failed";
	case AX_I3C_ERR_CCC:		return "CCC failed";
	case AX_I3C_ERR_IBI:		return "IBI error";
	case AX_I3C_ERR_HOT_JOIN:	return "hot-join error";
	case AX_I3C_ERR_PARITY:		return "parity error";
	case AX_I3C_ERR_CRC:		return "CRC error";
	case AX_I3C_ERR_BUS:		return "bus error";
	case AX_I3C_ERR_FIFO:		return "FIFO error";
	case AX_I3C_ERR_DATA_MISMATCH:	return "data mismatch";
	case AX_I3C_ERR_INVALID_PARAM:	return "invalid parameter";
	default:
		return err == -ENOSYS ? "not supported" : "unknown error";
	}
}

enum i3c_bus_mode {
	I3C_BUS_MODE_PURE,
	I3C_BUS_MODE_MIXED_FAST,
	I3C_BUS_MODE_MIXED_LIMITED,
	I3C_BUS_MODE_MIXED_SLOW,
};

/* State of one 7-bit address on the bus, 2 bits per address in addrslots */
enum ax_i3c_addr_slot_status {
	AX_I3C_ADDR_SLOT_FREE,
	AX_I3C_ADDR_SLOT_RSVD,
	AX_I3C_ADDR_SLOT_I2C_DEV,
	AX_I3C_ADDR_SLOT_I3C_DEV,
	AX_I3C_ADDR_SLOT_STATUS_MASK = 3,
};

struct ax_i3c_bus {
    int id; /* bus number */
    unsigned long addrslots[((I2C_MAX_ADDR + 1) * 2) / BITS_PER_LONG];
    enum i3c_bus_mode mode;
    struct {
		unsigned long i3c;
		unsigned long i2c;
	} scl_rate;	/* Hz; 0 lets the driver use its default */
};

static inline enum ax_i3c_addr_slot_status
ax_i3c_bus_get_addr_slot_status(const struct ax_i3c_bus *bus, u16 addr)
{
	unsigned int bitpos = addr * 2;

	if (addr > I2C_MAX_ADDR)
		return AX_I3C_ADDR_SLOT_RSVD;

	return (bus->addrslots[bitpos / BITS_PER_LONG] >>
		(bitpos % BITS_PER_LONG)) & AX_I3C_ADDR_SLOT_STATUS_MASK;
}

static inline void
ax_i3c_bus_set_addr_slot_status(struct ax_i3c_bus *bus, u16 addr,
				enum ax_i3c_addr_slot_status status)
{
	unsigned int bitpos = addr * 2;
	unsigned long *ptr;

	if (addr > I2C_MAX_ADDR)
		return;

	ptr = &bus->addrslots[bitpos / BITS_PER_LONG];
	*ptr &= ~((unsigned long)AX_I3C_ADDR_SLOT_STATUS_MASK <<
		  (bitpos % BITS_PER_LONG));
	*ptr |= (unsigned long)status << (bitpos % BITS_PER_LONG);
}

static inline const char *ax_i3c_bus_mode_str(enum i3c_bus_mode mode)
{
	switch (mode) {
	case I3C_BUS_MODE_PURE:			return "pure";
	case I3C_BUS_MODE_MIXED_FAST:		return "mixed-fast";
	case I3C_BUS_MODE_MIXED_LIMITED:	return "mixed-limited";
	case I3C_BUS_MODE_MIXED_SLOW:		return "mixed-slow";
	default:				return "unknown";
	}
}

/*
 * Returns the persistent state of bus @id, or NULL when @id is out of range.
 * A bus starts in I3C_BUS_MODE_MIXED_SLOW with the driver's default SCL
 * rates. Change mode / scl_rate before ax_i3c_bus_init() to override them.
 */
struct ax_i3c_bus *ax_i3c_get_bus(uint id);


#define AX_I3C_MAX	AX_I3C_MAX_BUS

struct ax_i3c_ctrl;
struct ax_i3c_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_i3c_driver {
	const char *name;
	const struct ax_i3c_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_i3c_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_i3c_driver *drv;
};

/* Runtime instance */
struct ax_i3c_ctrl {
	const struct ax_i3c_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_I3C_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_i3c_desc, i3c_##_id, ax_i3c_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_i3c_ctrl *ax_i3c_get(uint id);	/* NULL: no controller/driver */
int ax_i3c_list(void);				/* print id -> driver map */

#define AX_I3C_CALL(id, op, ...)					\
({								\
	struct ax_i3c_ctrl *__c = ax_i3c_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

struct ax_i3c_ops {
    int (*probe)(struct ax_i3c_ctrl *c);		/* once, on first use; optional */
    int (*bus_init)(struct ax_i3c_ctrl *c, struct ax_i3c_bus *bus);
    int (*do_daa)(struct ax_i3c_ctrl *c, struct ax_i3c_bus *bus);
    int (*attach_dev)(struct ax_i3c_ctrl *c, struct ax_i3c_bus *bus, u8 slv_addr, u8 slot);
    int (*detach_dev)(struct ax_i3c_ctrl *c, struct ax_i3c_bus *bus, u8 slot);
    int (*read)(struct ax_i3c_ctrl *c, struct ax_i3c_bus *bus, uint slv_addr, uint reg, uint len, u8 *buf);
    int (*write)(struct ax_i3c_ctrl *c, struct ax_i3c_bus *bus, uint slv_addr, uint reg, uint len, u8 *buf);
};

/* @bus comes from ax_i3c_get_bus(); bus->id selects the controller */
#define AX_I3C_BUS_CALL(bus, op, ...)\
    ((bus) ? AX_I3C_CALL((bus)->id, op, (bus), ##__VA_ARGS__) : -AX_I3C_ERR_INVALID_PARAM)

static inline int ax_i3c_bus_init(struct ax_i3c_bus *bus)
{ return AX_I3C_BUS_CALL(bus, bus_init); }
static inline int ax_i3c_do_daa(struct ax_i3c_bus *bus)
{ return AX_I3C_BUS_CALL(bus, do_daa); }
static inline int ax_i3c_attach_dev(struct ax_i3c_bus *bus, u8 slv_addr, u8 slot)
{ return AX_I3C_BUS_CALL(bus, attach_dev, slv_addr, slot); }
static inline int ax_i3c_detach_dev(struct ax_i3c_bus *bus, u8 slot)
{ return AX_I3C_BUS_CALL(bus, detach_dev, slot); }
static inline int ax_i3c_read(struct ax_i3c_bus *bus, uint slv_addr, uint reg, uint len, u8 *buf)
{ return AX_I3C_BUS_CALL(bus, read, slv_addr, reg, len, buf); }
static inline int ax_i3c_write(struct ax_i3c_bus *bus, uint slv_addr, uint reg, uint len, u8 *buf)
{ return AX_I3C_BUS_CALL(bus, write, slv_addr, reg, len, buf); }

#endif /* __AX_I3C_H */

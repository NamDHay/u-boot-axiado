// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __I3C_H
#define __I3C_H

#define I3C_BUS_MAX_DEVS		11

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

struct ax_i3c_ops {
    int (*bus_init)(u8 bus);
    int (*do_daa)(u8 bus);
    int (*attach_dev)(u8 bus, u8 slv_addr, u8 slot);
    int (*detach_dev)(u8 bus, u8 slot);
    int (*read)(u8 bus, uint slv_addr, uint reg, uint len, u8 *buf);
    int (*write)(u8 bus, uint slv_addr, uint reg, uint len, u8 *buf);
};

extern struct ax_i3c_ops i3c;

static inline int ax_i3c_bus_init(u8 bus) {  
    if (i3c.bus_init == NULL) return -ENOSYS;

    return i3c.bus_init(bus); 
}

static inline int ax_i3c_do_daa(u8 bus) {  
    if (i3c.do_daa == NULL) return -ENOSYS;

    return i3c.do_daa(bus); 
}

static inline int ax_i3c_attach_dev(u8 bus, u8 slv_addr, u8 slot) {  
    if (i3c.attach_dev == NULL) return -ENOSYS;

    return i3c.attach_dev(bus, slv_addr, slot); 
}

static inline int ax_i3c_detach_dev(u8 bus, u8 slot) {  
    if (i3c.detach_dev == NULL) return -ENOSYS;

    return i3c.detach_dev(bus, slot); 
}

static inline int ax_i3c_read(u8 bus, uint slv_addr, uint reg, uint len, u8 *buf) {  
    if (i3c.read == NULL) return -ENOSYS;

    return i3c.read(bus, slv_addr, reg, len, buf); 
}

static inline int ax_i3c_write(u8 bus, uint slv_addr, uint reg, uint len, u8 *buf) {  
    if (i3c.write == NULL) return -ENOSYS;

    return i3c.write(bus, slv_addr, reg, len, buf); 
}

#endif /* __I3C_H */



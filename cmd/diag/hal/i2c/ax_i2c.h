// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __I2C_H
#define __I2C_H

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

struct ax_i2c_ops {
    int (*set_bus_speed)(uint bus, unsigned int speed);
    int (*read)(uint bus, uint addr, uint reg, uint len, u8 *buf);
    int (*write)(uint bus, uint addr, uint reg, uint len, u8 *buf);
};

extern struct ax_i2c_ops i2c;

static inline int ax_i2c_set_bus_speed(uint bus, unsigned int speed) {  
    if (i2c.set_bus_speed == NULL) return -ENOSYS;

    return i2c.set_bus_speed(bus, speed); 
}

static inline int ax_i2c_read(uint bus, uint addr, uint reg, uint len, u8 *buf) {  
    if (i2c.read == NULL) return -ENOSYS;

    return i2c.read(bus, addr, reg, len, buf); 
}

static inline int ax_i2c_write(uint bus, uint addr, uint reg, uint len, u8 *buf) {  
    if (i2c.write == NULL) return -ENOSYS;

    return i2c.write(bus, addr, reg, len, buf); 
}

#endif /* __I2C_H */


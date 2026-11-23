// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_EEPROM_H
#define __AX_EEPROM_H

#include <linux/types.h>

#define AX_EEPROM_I2C_SPEED	100000
#define AX_EEPROM_MAX_RW_SIZE	256

/* Typical EEPROM write cycle time (could be replaced by ACK polling) */
#define AX_EEPROM_WRITE_DELAY_MS 10

/* memtest limits, see ax_eeprom_memtest() */
#define AX_EEPROM_MT_ADDR_SPACE	0x100
#define AX_EEPROM_MT_DEF_PAGE	8

enum ax_eeprom_bus_type {
	AX_EEPROM_BUS_I2C = 0,
	AX_EEPROM_BUS_I3C,
};

enum AX_EEPROM_ERR {
    AX_EEPROM_ERR_NONE          = 0x00,
    AX_EEPROM_ERR_INIT          = 0x01,
    AX_EEPROM_ERR_NOT_FOUND     = 0x02,
    AX_EEPROM_ERR_READ          = 0x03,
    AX_EEPROM_ERR_WRITE         = 0x04,
    AX_EEPROM_ERR_TIMEOUT       = 0x05,
    AX_EEPROM_ERR_VERIFY        = 0x06,
    AX_EEPROM_ERR_DATA_MISMATCH = 0x07,
    AX_EEPROM_ERR_INVALID_PARAM = 0x08,
    AX_EEPROM_ERR_PROTECTED     = 0x09,
    AX_EEPROM_ERR_CAPACITY      = 0x0A,
};

/*
 * HAL functions return 0 on success or a negative AX_EEPROM_ERR code
 * (-AX_EEPROM_ERR_x). -ENOSYS (op missing in the I2C/I3C HAL), -ENOMEM and
 * -EINTR (memtest aborted by Ctrl+C) are passed through unchanged.
 */
static inline const char *ax_eeprom_err_str(int err)
{
	switch (err < 0 ? -err : err) {
	case AX_EEPROM_ERR_NONE:		return "OK";
	case AX_EEPROM_ERR_INIT:		return "init failed";
	case AX_EEPROM_ERR_NOT_FOUND:		return "device not found (NACK)";
	case AX_EEPROM_ERR_READ:		return "read failed";
	case AX_EEPROM_ERR_WRITE:		return "write failed";
	case AX_EEPROM_ERR_TIMEOUT:		return "timeout";
	case AX_EEPROM_ERR_VERIFY:		return "verify failed";
	case AX_EEPROM_ERR_DATA_MISMATCH:	return "data mismatch";
	case AX_EEPROM_ERR_INVALID_PARAM:	return "invalid parameter";
	case AX_EEPROM_ERR_PROTECTED:		return "write protected";
	case AX_EEPROM_ERR_CAPACITY:		return "out of capacity";
	default:
		switch (err) {
		case -ENOSYS:	return "not supported";
		case -ENOMEM:	return "out of memory";
		case -EINTR:	return "aborted";
		default:	return "unknown error";
		}
	}
}

struct ax_eeprom_dev {
    enum ax_eeprom_bus_type type;
    uint bus;
    uint addr;
};

/** Initialise the underlying I2C/I3C bus for @dev. */
int ax_eeprom_init(struct ax_eeprom_dev *dev);

/** Read @len bytes from @offset into @buf. */
int ax_eeprom_read(struct ax_eeprom_dev *dev, uint offset, uint len, u8 *buf);

/**
 * Write @len bytes from @buf to @offset. On I2C this waits for the internal
 * write cycle before returning.
 */
int ax_eeprom_write(struct ax_eeprom_dev *dev, uint offset, uint len,
        const u8 *buf);

/**
 * Non-destructive memory test: backup, write/verify patterns
 * (0x00/0xff/0x55/0xaa/addr/~addr), restore. Only the first
 * AX_EEPROM_MT_ADDR_SPACE bytes are reachable (1-byte register address).
 * Returns 0 on pass, negative AX_EEPROM_ERR code on failure.
 */
int ax_eeprom_memtest(struct ax_eeprom_dev *dev, uint offset, uint len,
        uint loops, uint page);

#endif /* __AX_EEPROM_H */

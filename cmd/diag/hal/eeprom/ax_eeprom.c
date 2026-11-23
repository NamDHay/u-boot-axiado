// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <command.h>
#include <console.h>
#include <malloc.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <linux/delay.h>
#include <linux/kernel.h>
#include <linux/string.h>

#include "ax_eeprom.h"
#include "ax_i2c.h"
#include "ax_i3c.h"

/*
 * Translate a (negative) AX_I2C_ERR/AX_I3C_ERR code from the bus HAL into an
 * AX_EEPROM_ERR code. @def is the generic error (READ/WRITE/INIT) used when
 * there is no more specific match. -ENOSYS is passed through.
 */
static int ax_eeprom_map_err(struct ax_eeprom_dev *dev, int ret, int def)
{
	int e = -ret;

	if (!ret)
		return 0;
	if (ret == -ENOSYS)
		return ret;

	if (dev->type == AX_EEPROM_BUS_I2C) {
		if (e == AX_I2C_ERR_NACK)
			return -AX_EEPROM_ERR_NOT_FOUND;
		if (e == AX_I2C_ERR_TIMEOUT)
			return -AX_EEPROM_ERR_TIMEOUT;
		if (e == AX_I2C_ERR_INVALID_PARAM)
			return -AX_EEPROM_ERR_INVALID_PARAM;
	} else {
		if (e == AX_I3C_ERR_NACK)
			return -AX_EEPROM_ERR_NOT_FOUND;
		if (e == AX_I3C_ERR_TIMEOUT)
			return -AX_EEPROM_ERR_TIMEOUT;
		if (e == AX_I3C_ERR_INVALID_PARAM)
			return -AX_EEPROM_ERR_INVALID_PARAM;
	}

	return -def;
}

int ax_eeprom_read(struct ax_eeprom_dev *dev, uint offset, uint len, u8 *buf)
{
	int ret;

	if (!dev || !buf || !len)
		return -AX_EEPROM_ERR_INVALID_PARAM;

	switch (dev->type) {
	case AX_EEPROM_BUS_I2C:
		ret = ax_i2c_read(dev->bus, dev->addr, offset, len, buf);
		break;
	case AX_EEPROM_BUS_I3C:
		ret = ax_i3c_read(dev->bus, dev->addr, offset, len, buf);
		break;
	default:
		return -AX_EEPROM_ERR_INVALID_PARAM;
	}

	return ax_eeprom_map_err(dev, ret, AX_EEPROM_ERR_READ);
}

int ax_eeprom_write(struct ax_eeprom_dev *dev, uint offset, uint len,
		    const u8 *buf)
{
	int ret;

	if (!dev || !buf || !len)
		return -AX_EEPROM_ERR_INVALID_PARAM;

	switch (dev->type) {
	case AX_EEPROM_BUS_I2C:
		ret = ax_i2c_write(dev->bus, dev->addr, offset, len, (u8 *)buf);
		if (ret)
			break;
		/* Wait for the internal write cycle */
		mdelay(AX_EEPROM_WRITE_DELAY_MS);
		break;
	case AX_EEPROM_BUS_I3C:
		ret = ax_i3c_write(dev->bus, dev->addr, offset, len, (u8 *)buf);
		break;
	default:
		return -AX_EEPROM_ERR_INVALID_PARAM;
	}

	return ax_eeprom_map_err(dev, ret, AX_EEPROM_ERR_WRITE);
}

int ax_eeprom_init(struct ax_eeprom_dev *dev)
{
	int ret;

	if (!dev)
		return -AX_EEPROM_ERR_INVALID_PARAM;

	switch (dev->type) {
	case AX_EEPROM_BUS_I2C:
		ret = ax_i2c_set_bus_speed(dev->bus, AX_EEPROM_I2C_SPEED);
		break;
	case AX_EEPROM_BUS_I3C:
		ret = ax_i3c_bus_init(dev->bus);
		if (!ret)
			ret = ax_i3c_attach_dev(dev->bus, dev->addr, 11);
		break;
	default:
		return -AX_EEPROM_ERR_INVALID_PARAM;
	}

	return ax_eeprom_map_err(dev, ret, AX_EEPROM_ERR_INIT);
}

/*
 * memtest limits:
 * - The I2C HAL sends a single byte register address, so only the first
 *   256 bytes behind one slave address are reachable.
 * - The Cadence I2C FIFO is 16 bytes (1 byte reg + data), so transfers are
 *   split into chunks of at most EEPROM_MT_CHUNK bytes, never crossing an
 *   EEPROM page boundary.
 */
#define EEPROM_MT_CHUNK         8

enum {
	EEPROM_MT_PAT_00 = 0,
	EEPROM_MT_PAT_FF,
	EEPROM_MT_PAT_55,
	EEPROM_MT_PAT_AA,
	EEPROM_MT_PAT_ADDR,     /* byte = offset */
	EEPROM_MT_PAT_NADDR,    /* byte = ~offset */
	EEPROM_MT_PAT_COUNT,
};

static const char *const eeprom_mt_pat_name[EEPROM_MT_PAT_COUNT] = {
	"0x00", "0xff", "0x55", "0xaa", "address", "~address",
};

static u8 eeprom_mt_pattern(int pat, uint off)
{
	switch (pat) {
	case EEPROM_MT_PAT_00:    return 0x00;
	case EEPROM_MT_PAT_FF:    return 0xff;
	case EEPROM_MT_PAT_55:    return 0x55;
	case EEPROM_MT_PAT_AA:    return 0xaa;
	case EEPROM_MT_PAT_ADDR:  return (u8)off;
	case EEPROM_MT_PAT_NADDR: return (u8)~off;
	default:                  return 0;
	}
}

/* Length of the next transfer at @off: <= chunk, never crosses a page. */
static uint eeprom_mt_xfer_len(uint off, uint end, uint page)
{
	uint chunk = min_t(uint, page, EEPROM_MT_CHUNK);
	uint page_left = page - (off % page);
	uint n = min3(chunk, page_left, end - off);

	return n;
}

static int eeprom_mt_write_range(struct ax_eeprom_dev *dev, uint offset,
								 uint len, uint page, const u8 *buf)
{
	uint off = offset, end = offset + len, n;
	int ret;

	while (off < end) {
		n = eeprom_mt_xfer_len(off, end, page);
		ret = ax_eeprom_write(dev, off, n, buf + (off - offset));
		if (ret) {
			printf("  write failed at 0x%02x (len %u): %s (%d)\n", off, n,
				   ax_eeprom_err_str(ret), ret);
			return ret;
		}
		off += n;
	}

	return 0;
}

static int eeprom_mt_read_range(struct ax_eeprom_dev *dev, uint offset,
								uint len, u8 *buf)
{
	uint off = offset, end = offset + len, n;
	int ret;

	while (off < end) {
		n = min_t(uint, EEPROM_MT_CHUNK, end - off);
		ret = ax_eeprom_read(dev, off, n, buf + (off - offset));
		if (ret) {
			printf("  read failed at 0x%02x (len %u): %s (%d)\n", off, n,
				   ax_eeprom_err_str(ret), ret);
			return ret;
		}
		off += n;
	}

	return 0;
}

/*
 * Non-destructive EEPROM memory test:
 *   backup -> for each pattern: write, read back, compare -> restore.
 */
int ax_eeprom_memtest(struct ax_eeprom_dev *dev, uint offset,
								 uint len, uint loops, uint page)
{
	u8 *backup, *wbuf, *rbuf;
	uint i, loop, errs = 0, errs_pat;
	int pat, ret, rret;

	if (!dev)
		return -AX_EEPROM_ERR_INVALID_PARAM;

	if (!len || offset >= AX_EEPROM_MT_ADDR_SPACE ||
	    len > AX_EEPROM_MT_ADDR_SPACE - offset) {
		printf("Invalid range 0x%x+0x%x (max 0x%x)\n",
			   offset, len, AX_EEPROM_MT_ADDR_SPACE);
		return len ? -AX_EEPROM_ERR_CAPACITY : -AX_EEPROM_ERR_INVALID_PARAM;
	}

	if (!page || page > AX_EEPROM_MT_ADDR_SPACE || (page & (page - 1))) {
		printf("Invalid page size %u (power of 2, <= %u)\n",
			   page, AX_EEPROM_MT_ADDR_SPACE);
		return -AX_EEPROM_ERR_INVALID_PARAM;
	}

	backup = malloc(len);
	wbuf = malloc(len);
	rbuf = malloc(len);
	if (!backup || !wbuf || !rbuf) {
		ret = -ENOMEM;
		goto out_free;
	}

	printf("EEPROM memtest: %s bus %u addr 0x%02x range 0x%02x-0x%02x, "
		   "page %u, %u loop(s)\n",
		   dev->type == AX_EEPROM_BUS_I2C ? "i2c" : "i3c",
		   dev->bus, dev->addr, offset, offset + len - 1, page, loops);

	/* Backup original content */
	ret = eeprom_mt_read_range(dev, offset, len, backup);
	if (ret) {
		printf("Backup read failed: %s (%d)\n", ax_eeprom_err_str(ret), ret);
		goto out_free;
	}

	for (loop = 0; loop < loops; loop++) {
		for (pat = 0; pat < EEPROM_MT_PAT_COUNT; pat++) {
			if (ctrlc()) {
				printf("\nAborted by user\n");
				ret = -EINTR;
				goto out_restore;
			}

			for (i = 0; i < len; i++)
				wbuf[i] = eeprom_mt_pattern(pat, offset + i);

			printf("  loop %u pattern %-8s: ", loop, eeprom_mt_pat_name[pat]);

			ret = eeprom_mt_write_range(dev, offset, len, page, wbuf);
			if (ret)
				goto out_restore;

			memset(rbuf, ~wbuf[0], len);
			ret = eeprom_mt_read_range(dev, offset, len, rbuf);
			if (ret)
				goto out_restore;

			errs_pat = 0;
			for (i = 0; i < len; i++) {
				if (rbuf[i] == wbuf[i])
					continue;
				if (errs_pat < 8)
					printf("\n    mismatch @0x%02x: wrote 0x%02x read 0x%02x",
						   offset + i, wbuf[i], rbuf[i]);
				errs_pat++;
			}

			if (errs_pat) {
				printf("\n    FAIL (%u byte(s) mismatch)\n", errs_pat);
				errs += errs_pat;
			} else {
				printf("OK\n");
			}
		}
	}

out_restore:
	/* Always restore original content */
	rret = eeprom_mt_write_range(dev, offset, len, page, backup);
	if (!rret)
		rret = eeprom_mt_read_range(dev, offset, len, rbuf);
	if (!rret && memcmp(rbuf, backup, len))
		rret = -AX_EEPROM_ERR_VERIFY;
	if (rret)
		printf("WARNING: restoring original EEPROM content failed: %s (%d)\n",
			   ax_eeprom_err_str(rret), rret);
	else
		printf("Original content restored\n");

	if (!ret && errs)
		ret = -AX_EEPROM_ERR_DATA_MISMATCH;
	if (!ret)
		ret = rret;

	printf("EEPROM memtest %s (%u error(s))\n", ret ? "FAILED" : "PASSED",
		   errs);

out_free:
	free(backup);
	free(wbuf);
	free(rbuf);

	return ret;
}

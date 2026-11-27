// SPDX-License-Identifier: GPL-2.0+
/*
 * Analogix ANX7688 display bridge driver (HDMI bridge ops)
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * The chip is reached over I2C through the ax_i2c HAL.
 *
 * Every address, register, mask and ID in the "Dummy values" block below
 * is a dummy value, NOT taken from the datasheet. Replace the whole block
 * before using the driver on a board: with dummy values the driver talks to
 * whatever sits at the dummy I2C address, and its writes can hit that device.
 */

#include <dm.h>
#include <stdio.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/iopoll.h>
#include <linux/string.h>
#include <linux/types.h>

#include "ax_i2c.h"
#include "ax_hdmi_bridge.h"

/* ---- Bus (real) --------------------------------------------------- */

#define ANX7688_I2C_BUS         16          /* AX3000_CSR_BASE_ADRS_I2C */
#define ANX7688_I2C_SPEED_HZ    100000

/* ---- Dummy values: replace from the datasheet --------------------- */

#define ANX7688_I2C_ADDR        0x2c        /* dummy: 7-bit register page */
#define ANX7688_EDID_I2C_ADDR   0x50        /* dummy: EDID/DDC address */

#define ANX7688_REG_CHIP_ID_H   0x00        /* dummy */
#define ANX7688_REG_CHIP_ID_L   0x01        /* dummy */
#define ANX7688_CHIP_ID         0x7688      /* dummy expected {H, L} */

#define ANX7688_REG_CTRL        0x10        /* dummy */
#define ANX7688_CTRL_ENABLE     BIT(0)      /* dummy */

#define ANX7688_REG_RESET       0x11        /* dummy */
#define ANX7688_RESET_ASSERT    0x01        /* dummy */
#define ANX7688_RESET_DEASSERT  0x00        /* dummy */

#define ANX7688_REG_STATUS      0x20        /* dummy */
#define ANX7688_STATUS_HPD      BIT(0)      /* dummy */
#define ANX7688_STATUS_LINK_UP  BIT(1)      /* dummy */

/* ---- Timing (ms / us) --------------------------------------------- */

#define ANX7688_READY_TIMEOUT_MS    1000    /* chip answers on I2C */
#define ANX7688_READY_POLL_US       10000
#define ANX7688_RESET_HOLD_MS       10      /* reset asserted */
#define ANX7688_EDID_CHUNK          32      /* bytes per I2C read */

#define EDID_HEADER_LEN             8

static int anx7688_read(uint reg, u8 *val)
{
    return ax_i2c_read(ANX7688_I2C_BUS, ANX7688_I2C_ADDR, reg, 1, val);
}

static int anx7688_write(uint reg, u8 val)
{
    return ax_i2c_write(ANX7688_I2C_BUS, ANX7688_I2C_ADDR, reg, 1, &val);
}

static int anx7688_update_bits(uint reg, u8 mask, u8 set)
{
    u8 val;
    int ret;

    ret = anx7688_read(reg, &val);
    if (ret)
        return ret;

    val = (val & ~mask) | (set & mask);
    return anx7688_write(reg, val);
}

static int anx7688_probe_op(void)
{
    u8 val;

    return anx7688_read(ANX7688_REG_CHIP_ID_L, &val);
}

/* Wait until the chip answers on I2C */
static int anx7688_wait_ready(void)
{
    int ret, rc;

    ret = read_poll_timeout(anx7688_probe_op, rc, rc == 0,
                            ANX7688_READY_POLL_US,
                            ANX7688_READY_TIMEOUT_MS * 1000);
    if (ret)
        printf("ANX7688: no answer on I2C_%d addr 0x%02x: %s (%d)\n",
               ANX7688_I2C_BUS, ANX7688_I2C_ADDR, ax_i2c_err_str(rc), rc);

    return ret;
}

static int anx7688_reset(void)
{
    int ret;

    ret = anx7688_write(ANX7688_REG_RESET, ANX7688_RESET_ASSERT);
    if (ret)
        return ret;

    mdelay(ANX7688_RESET_HOLD_MS);

    ret = anx7688_write(ANX7688_REG_RESET, ANX7688_RESET_DEASSERT);
    if (ret)
        return ret;

    return anx7688_wait_ready();
}

static int anx7688_enable(void)
{
    return anx7688_update_bits(ANX7688_REG_CTRL, ANX7688_CTRL_ENABLE,
                               ANX7688_CTRL_ENABLE);
}

static int anx7688_disable(void)
{
    return anx7688_update_bits(ANX7688_REG_CTRL, ANX7688_CTRL_ENABLE, 0);
}

static int anx7688_init(void)
{
    int ret;

    ret = ax_i2c_set_bus_speed(ANX7688_I2C_BUS, ANX7688_I2C_SPEED_HZ);
    if (ret) {
        printf("ANX7688: I2C_%d set speed failed: %s (%d)\n",
               ANX7688_I2C_BUS, ax_i2c_err_str(ret), ret);
        return ret;
    }

    return anx7688_wait_ready();
}

static int anx7688_deinit(void)
{
    return anx7688_disable();
}

static int anx7688_get_chip_id(u32 *id)
{
    u8 hi, lo;
    int ret;

    if (!id)
        return -EINVAL;

    ret = anx7688_read(ANX7688_REG_CHIP_ID_H, &hi);
    if (ret)
        return ret;
    ret = anx7688_read(ANX7688_REG_CHIP_ID_L, &lo);
    if (ret)
        return ret;

    *id = (hi << 8) | lo;

    if (*id != ANX7688_CHIP_ID) {
        printf("ANX7688: chip id 0x%04x, expected 0x%04x\n", *id,
               ANX7688_CHIP_ID);
        return -AX_I2C_ERR_DATA_MISMATCH;
    }

    return 0;
}

static int anx7688_get_status(u32 *status)
{
    u8 reg;
    int ret;

    if (!status)
        return -EINVAL;

    ret = anx7688_read(ANX7688_REG_STATUS, &reg);
    if (ret)
        return ret;

    *status = 0;
    if (reg & ANX7688_STATUS_HPD)
        *status |= AX_BRIDGE_STATUS_HPD;
    if (reg & ANX7688_STATUS_LINK_UP)
        *status |= AX_BRIDGE_STATUS_LINK_UP;

    ret = anx7688_read(ANX7688_REG_CTRL, &reg);
    if (ret)
        return ret;
    if (reg & ANX7688_CTRL_ENABLE)
        *status |= AX_BRIDGE_STATUS_ENABLED;

    return 0;
}

static int anx7688_get_hpd(bool *connected)
{
    u32 status;
    int ret;

    if (!connected)
        return -EINVAL;

    ret = anx7688_get_status(&status);
    if (ret)
        return ret;

    *connected = !!(status & AX_BRIDGE_STATUS_HPD);
    return 0;
}

static int anx7688_read_edid(u8 *buf, u32 size)
{
    static const u8 edid_header[EDID_HEADER_LEN] = {
        0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00,
    };
    u32 off, len;
    int ret;

    if (!buf || !size || size % AX_BRIDGE_EDID_BLOCK_SIZE)
        return -EINVAL;

    for (off = 0; off < size; off += len) {
        len = min_t(u32, ANX7688_EDID_CHUNK, size - off);

        ret = ax_i2c_read(ANX7688_I2C_BUS, ANX7688_EDID_I2C_ADDR, off,
                          len, buf + off);
        if (ret) {
            printf("ANX7688: EDID read at 0x%x failed: %s (%d)\n", off,
                   ax_i2c_err_str(ret), ret);
            return ret;
        }
    }

    if (memcmp(buf, edid_header, EDID_HEADER_LEN)) {
        printf("ANX7688: bad EDID header\n");
        return -AX_I2C_ERR_DATA_MISMATCH;
    }

    return 0;
}

struct ax_hdmi_bridge_ops hdmi_bridge = {
    .reset = anx7688_reset,
    .init = anx7688_init,
    .deinit = anx7688_deinit,

    .enable = anx7688_enable,
    .disable = anx7688_disable,

    .get_chip_id = anx7688_get_chip_id,
    .get_hpd = anx7688_get_hpd,
    .get_status = anx7688_get_status,

    .read_edid = anx7688_read_edid,
};

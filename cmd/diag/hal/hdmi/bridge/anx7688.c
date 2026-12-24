// SPDX-License-Identifier: GPL-2.0+
/*
 * Analogix ANX7688 display bridge driver (HDMI bridge ops)
 *
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * HDMI 2.0 to DisplayPort-over-USB-C bridge. References:
 *   AA-003034-DS  ANX7688 Datasheet
 *   AA-003037-RS  ANX7688 Register Specification
 *   AA-003615-PG  ANX7688 Programming Guide
 *   ANX7688_bring-up, 7678_init.c (init flow)
 *
 * Control bus: the chip answers at several fixed I2C addresses, and
 * the driver uses two of them (0x50 and 0x58 in the 8-bit form). init() takes
 * the bus (I2C or I3C controller, speed) from dev->client and builds one
 * struct ax_i2c_client per address, so dev->client->addr is not used. On I3C
 * the clients take ANX7688_NUM_CLIENTS device slots, counting down from
 * dev->client->i3c_slot.
 *
 * Pins: dev->priv must point to a struct ax_hdmi_bridge_priv:
 *   sleep_pin    -> POWER_EN  (high = work mode, low = standby)
 *   reset_pin    -> RESET_N   (active low)
 *   hotplug_pin  <- HDMI_HPD  (high = sink connected). Optional: with
 *                   AX_BRIDGE_PIN_NONE the hot-plug state is read from
 *                   the display status register instead.
 * CABLE_DET only goes to a test point, so the driver powers the chip up
 * without waiting for a cable.
 *
 * EDID: the HDMI DDC lines go to the display controller, not to this
 * control bus, so there is no read_edid op here and dev->edid_addr is not
 * used.
 */

#include <dm.h>
#include <stdio.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/iopoll.h>
#include <linux/string.h>
#include <linux/types.h>

#include "ax_gpio.h"
#include "ax_i2c.h"
#include "ax_i3c.h"
#include "ax_hdmi_bridge.h"

/* ---- I2C addresses (7-bit; the documents use the 8-bit form) -------- */
enum anx7688_client_id {
    ANX7688_DP,             /* 0x50: chip ID, firmware (OCM) status */
    ANX7688_TCPC,           /* 0x58: TCPC, display status and control */
    ANX7688_NUM_CLIENTS,
};

static const u8 anx7688_addr[ANX7688_NUM_CLIENTS] = {
    [ANX7688_DP]   = 0x28,
    [ANX7688_TCPC] = 0x2c,
};

/* ---- ANX7688_DP registers (7678_init.c) ------------------------------ */
#define ANX7688_REG_VENDOR_ID_L     0x00
#define ANX7688_REG_VENDOR_ID_H     0x01
#define ANX7688_REG_DEVICE_ID_L     0x02
#define ANX7688_REG_DEVICE_ID_H     0x03
#define ANX7688_VENDOR_ID           0xaaaa
#define ANX7688_DEVICE_ID           0x7688

/*
 * GPIO10 function. The firmware (OCM) sets it to UART when it has started;
 * the pin only works as the DP hot-plug input after the host sets DP_HPD.
 */
#define ANX7688_REG_GPIO10_FUNC     0x62
#define ANX7688_GPIO10_UART         0x04
#define ANX7688_GPIO10_DP_HPD       0x01
/* EEPROM load status 0 (PG table 5-4): 1 = segment loaded */
#define ANX7688_REG_LOAD_STATUS0    0x12
#define ANX7688_LOAD_BOOT_FW        BIT(0)
#define ANX7688_LOAD_DISPLAY_FW     BIT(5)
#define ANX7688_LOAD_READY          (ANX7688_LOAD_BOOT_FW | \
                                     ANX7688_LOAD_DISPLAY_FW)

/* ---- ANX7688_TCPC registers (PG 5.3) -------------------------------- */
#define ANX7688_REG_DISP_FW_VER_H   0x80
#define ANX7688_REG_DISP_FW_VER_L   0x81
#define ANX7688_REG_DISP_STATUS     0x82
#define ANX7688_DISP_LINK_TRAINED   BIT(0)
#define ANX7688_DISP_HDMI_HPD       BIT(1)
#define ANX7688_REG_DISP_CTRL       0x83
#define ANX7688_DISP_CTRL_PD_DIS    BIT(0)  /* Power Delivery disabled */
#define ANX7688_DISP_CTRL_DP_DIS    BIT(1)  /* DisplayPort disabled */

/* ---- GPIO pins ------------------------------------------------------ */
/* ax_gpio_set_direction() values */
#define ANX7688_GPIO_DIR_OUT        0
#define ANX7688_GPIO_DIR_IN         1

#define ANX7688_POWER_EN_ON         1       /* POWER_EN: high = work mode */
#define ANX7688_RESET_PIN_ASSERT    0       /* RESET_N is active low */
#define ANX7688_HPD_PIN_CONNECTED   1       /* HDMI_HPD: high = connected */

/* ---- Timing (ms / us) ----------------------------------------------- */
#define ANX7688_POWER_OFF_MS        10      /* held off before power-up */
#define ANX7688_PWR_TO_RESET_MS     20      /* POWER_EN to RESET_N, > 10 ms */
#define ANX7688_RESET_TO_PWR_MS     1       /* RESET_N to POWER_EN at power-down */
#define ANX7688_READY_TIMEOUT_MS    1000    /* chip answers on the bus */
#define ANX7688_READY_POLL_US       1000
#define ANX7688_PD_DIS_DELAY_MS     50      /* after disabling Power Delivery */
#define ANX7688_GPIO10_TIMEOUT_MS   3000    /* firmware sets GPIO10 to UART */
#define ANX7688_FW_LOAD_TIMEOUT_MS  3200    /* firmware loaded from EEPROM */
#define ANX7688_FW_POLL_US          1000

/* anx7688_cfg.flags */
#define ANX7688_CFG_ENABLE_ON_INIT  BIT(0)  /* enable the output in init() */

/* Set by init(); the other ops fail with an INIT error until then */
/* Per-instance state (the driver keeps none of its own) */
struct anx7688_priv {
    struct ax_i2c_client client[ANX7688_NUM_CLIENTS];
    struct ax_hdmi_bridge_priv pins;
    bool ready;
};

/* The I2C and the I3C HAL number their error codes differently */
static int anx7688_err(struct anx7688_priv *p, int i2c_err, int i3c_err)
{
    return p->client[0].type == AX_CLIENT_BUS_I3C ? -i3c_err : -i2c_err;
}

static const char *anx7688_err_str(struct anx7688_priv *p, int err)
{
    return ax_i2c_client_err_str(&p->client[0], err);
}

static int anx7688_read(struct anx7688_priv *p, enum anx7688_client_id id, uint reg, u8 *val)
{
    return ax_i2c_client_read(&p->client[id], reg, 1, val);
}

static int anx7688_write(struct anx7688_priv *p, enum anx7688_client_id id, uint reg, u8 val)
{
    return ax_i2c_client_write(&p->client[id], reg, 1, &val);
}

static int anx7688_update_bits(struct anx7688_priv *p, enum anx7688_client_id id, uint reg, u8 mask,
                               u8 set)
{
    u8 val;
    int ret;

    ret = anx7688_read(p, id, reg, &val);
    if (ret)
        return ret;

    val = (val & ~mask) | (set & mask);
    return anx7688_write(p, id, reg, val);
}

/* Register value (0..255), or a negative bus error */
static int anx7688_read_op(struct anx7688_priv *p, enum anx7688_client_id id, uint reg)
{
    u8 val;
    int ret;

    ret = anx7688_read(p, id, reg, &val);

    return ret ? ret : val;
}

/*
 * Poll @reg until (value & @mask) == @want. Bus errors count as "not yet".
 */
static int anx7688_wait_reg(struct anx7688_priv *p, enum anx7688_client_id id, uint reg, u8 mask,
                            u8 want, u32 timeout_ms, const char *name)
{
    int ret, rc;

    ret = read_poll_timeout(anx7688_read_op, rc,
                            rc >= 0 && (rc & mask) == want,
                            ANX7688_FW_POLL_US, timeout_ms * 1000, p, id, reg);
    if (!ret)
        return 0;

    if (rc < 0)
        printf("ANX7688: %s (0x%02x:0x%02x) read failed: %s (%d)\n", name,
               anx7688_addr[id] << 1, reg, anx7688_err_str(p, rc), rc);
    else
        printf("ANX7688: %s (0x%02x:0x%02x) = 0x%02x, expected 0x%02x (mask 0x%02x)\n",
               name, anx7688_addr[id] << 1, reg, rc, want, mask);

    return ret;
}

/* ---- Pins and power -------------------------------------------------- */

static int anx7688_setup_out_pin(struct anx7688_priv *p, u8 pin, int value, const char *name)
{
    int ret;

    ret = ax_gpio_request(pin, "gpio");
    if (!ret)
        ret = ax_gpio_set_value(pin, value);
    if (!ret)
        ret = ax_gpio_set_direction(pin, ANX7688_GPIO_DIR_OUT);
    if (ret)
        printf("ANX7688: %s GPIO %u setup failed (%d)\n", name, pin, ret);

    return ret;
}

static bool anx7688_has_hpd_pin(struct anx7688_priv *p)
{
    return p->pins.hotplug_pin != AX_BRIDGE_PIN_NONE;
}

/*
 * POWER_EN and RESET_N as outputs holding the chip off; HDMI_HPD (when
 * wired) as input
 */
static int anx7688_setup_pins(struct anx7688_priv *p)
{
    int ret;

    ret = anx7688_setup_out_pin(p, p->pins.reset_pin,
                                ANX7688_RESET_PIN_ASSERT, "RESET_N");
    if (ret)
        return ret;

    ret = anx7688_setup_out_pin(p, p->pins.sleep_pin,
                                !ANX7688_POWER_EN_ON, "POWER_EN");
    if (ret || !anx7688_has_hpd_pin(p))
        return ret;

    ret = ax_gpio_request(p->pins.hotplug_pin, "gpio");
    if (!ret)
        ret = ax_gpio_set_direction(p->pins.hotplug_pin,
                                    ANX7688_GPIO_DIR_IN);
    if (ret)
        printf("ANX7688: HDMI_HPD GPIO %u setup failed (%d)\n",
               p->pins.hotplug_pin, ret);

    return ret;
}

/* PG 8.1: RESET_N low, then POWER_EN low */
static int anx7688_power_off(struct anx7688_priv *p)
{
    int ret;

    ret = ax_gpio_set_value(p->pins.reset_pin, ANX7688_RESET_PIN_ASSERT);
    if (ret)
        return ret;

    mdelay(ANX7688_RESET_TO_PWR_MS);

    return ax_gpio_set_value(p->pins.sleep_pin, !ANX7688_POWER_EN_ON);
}

/* DS 5.9.2: POWER_EN high, more than 10 ms later RESET_N high */
static int anx7688_power_on(struct anx7688_priv *p)
{
    int ret;

    ret = ax_gpio_set_value(p->pins.sleep_pin, ANX7688_POWER_EN_ON);
    if (ret)
        return ret;

    mdelay(ANX7688_PWR_TO_RESET_MS);

    return ax_gpio_set_value(p->pins.reset_pin,
                             !ANX7688_RESET_PIN_ASSERT);
}

/*
 * Hot-plug state: 0 / 1, or a negative error. From the HDMI_HPD pin when it
 * is wired, else from the display status register value @disp.
 */
static int anx7688_hpd_state(struct anx7688_priv *p, u8 disp)
{
    int val;

    if (!anx7688_has_hpd_pin(p))
        return !!(disp & ANX7688_DISP_HDMI_HPD);

    val = ax_gpio_get_value(p->pins.hotplug_pin);

    if (val < 0) {
        printf("ANX7688: HDMI_HPD GPIO %u read failed (%d)\n",
               p->pins.hotplug_pin, val);
        return val;
    }

    return val == ANX7688_HPD_PIN_CONNECTED;
}

/* ---- Chip bring-up --------------------------------------------------- */

static int anx7688_pd_disable_op(struct anx7688_priv *p)
{
    return anx7688_write(p, ANX7688_TCPC, ANX7688_REG_DISP_CTRL,
                         ANX7688_DISP_CTRL_PD_DIS);
}

/*
 * First write after RESET_N goes high: disable Power Delivery (and select
 * the CC1 connection). It is retried until the chip answers, so it is also
 * the test for a chip on the bus.
 */
static int anx7688_pd_disable(struct anx7688_priv *p)
{
    int ret, rc;

    ret = read_poll_timeout(anx7688_pd_disable_op, rc, rc == 0,
                            ANX7688_READY_POLL_US,
                            ANX7688_READY_TIMEOUT_MS * 1000, p);
    if (ret)
        printf("ANX7688: no answer on %s bus %u addr 0x%02x: %s (%d)\n",
               p->client[0].type == AX_CLIENT_BUS_I3C ? "I3C" : "I2C",
               p->client[ANX7688_TCPC].bus, anx7688_addr[ANX7688_TCPC],
               anx7688_err_str(p, rc), rc);

    return ret;
}

static int anx7688_read_id(struct anx7688_priv *p, uint reg_l, uint reg_h, u16 *id)
{
    u8 lo, hi;
    int ret;

    ret = anx7688_read(p, ANX7688_DP, reg_l, &lo);
    if (!ret)
        ret = anx7688_read(p, ANX7688_DP, reg_h, &hi);
    if (!ret)
        *id = (hi << 8) | lo;

    return ret;
}

static int anx7688_check_chip_id(struct anx7688_priv *p)
{
    u16 vendor, device;
    int ret;

    ret = anx7688_read_id(p, ANX7688_REG_VENDOR_ID_L, ANX7688_REG_VENDOR_ID_H,
                          &vendor);
    if (!ret)
        ret = anx7688_read_id(p, ANX7688_REG_DEVICE_ID_L,
                              ANX7688_REG_DEVICE_ID_H, &device);
    if (ret) {
        printf("ANX7688: chip ID read failed: %s (%d)\n",
               anx7688_err_str(p, ret), ret);
        return ret;
    }

    if (vendor != ANX7688_VENDOR_ID || device != ANX7688_DEVICE_ID) {
        printf("ANX7688: vendor 0x%04x device 0x%04x, expected 0x%04x 0x%04x\n",
               vendor, device, ANX7688_VENDOR_ID, ANX7688_DEVICE_ID);
        return anx7688_err(p, AX_I2C_ERR_DATA_MISMATCH,
                           AX_I3C_ERR_DATA_MISMATCH);
    }

    return 0;
}

/*
 * Init flow from 7678_init.c (ohio_hardware_power_ctrl), run right after
 * POWER_EN and RESET_N go high
 */
static int anx7688_fw_start(struct anx7688_priv *p)
{
    u8 ver_h = 0, ver_l = 0;
    int ret;

    ret = anx7688_pd_disable(p);
    if (ret)
        return ret;

    mdelay(ANX7688_PD_DIS_DELAY_MS);

    /*
     * The firmware sets GPIO10 to UART; give it back as DP_HPD. Without
     * this the chip does not see the DP sink hot-plug (0x70:0x82 bit 6).
     */
    ret = anx7688_wait_reg(p, ANX7688_DP, ANX7688_REG_GPIO10_FUNC, 0xff,
                           ANX7688_GPIO10_UART, ANX7688_GPIO10_TIMEOUT_MS,
                           "GPIO10 function");
    if (ret)
        return ret;

    ret = anx7688_write(p, ANX7688_DP, ANX7688_REG_GPIO10_FUNC,
                        ANX7688_GPIO10_DP_HPD);
    if (ret) {
        printf("ANX7688: GPIO10 function write failed: %s (%d)\n",
               anx7688_err_str(p, ret), ret);
        return ret;
    }

    /*
     * 7678_init.c polls 0x1a ("interface work") here, and goes on when that
     * times out. With Power Delivery disabled 0x1a stays 0 on the board, so
     * the driver checks that the boot and display firmware are loaded.
     */
    ret = anx7688_wait_reg(p, ANX7688_DP, ANX7688_REG_LOAD_STATUS0,
                           ANX7688_LOAD_READY, ANX7688_LOAD_READY,
                           ANX7688_FW_LOAD_TIMEOUT_MS, "firmware load status");
    if (ret)
        return ret;

    ret = anx7688_check_chip_id(p);
    if (ret)
        return ret;

    if (!anx7688_read(p, ANX7688_TCPC, ANX7688_REG_DISP_FW_VER_H, &ver_h) &&
        !anx7688_read(p, ANX7688_TCPC, ANX7688_REG_DISP_FW_VER_L, &ver_l))
        printf("ANX7688: display firmware %02x.%02x\n", ver_h, ver_l);

    return 0;
}

/* Power-cycle the chip and bring its firmware up */
static int anx7688_hw_init(struct anx7688_priv *p)
{
    int ret;

    ret = anx7688_power_off(p);
    if (!ret) {
        mdelay(ANX7688_POWER_OFF_MS);
        ret = anx7688_power_on(p);
    }
    if (ret) {
        printf("ANX7688: power sequence failed (%d)\n", ret);
        return ret;
    }

    return anx7688_fw_start(p);
}

/* Bring the bus up and give every chip address a client (and I3C slot) */
static int anx7688_setup_clients(struct anx7688_priv *p, const struct ax_i2c_client *base)
{
    u8 slot = base->i3c_slot ? base->i3c_slot : AX_I3C_DEFAULT_SLOT;
    int i, ret;

    if (base->type == AX_CLIENT_BUS_I3C && slot < ANX7688_NUM_CLIENTS)
        return -AX_I3C_ERR_INVALID_PARAM;

    for (i = 0; i < ANX7688_NUM_CLIENTS; i++) {
        p->client[i] = *base;
        p->client[i].addr = anx7688_addr[i];
        p->client[i].i3c_slot = slot - i;
    }

    /* I2C: sets the speed. I3C: inits the bus and attaches the first slot. */
    ret = ax_i2c_client_init(&p->client[0]);
    if (ret || base->type != AX_CLIENT_BUS_I3C)
        return ret;

    /* ax_i2c_client_init() would re-init the bus, so attach the rest here */
    for (i = 1; i < ANX7688_NUM_CLIENTS && !ret; i++)
        ret = ax_i3c_attach_dev(ax_i3c_get_bus(p->client[i].bus),
                                p->client[i].addr,
                                p->client[i].i3c_slot);

    return ret;
}

/* ---- Bridge ops ------------------------------------------------------ */

static int anx7688_init(struct ax_hdmi_bridge_ctrl *c, const struct ax_hdmi_bridge_dev *dev)
{
    struct anx7688_priv *p = c->priv;
    int ret;

    if (!dev || !dev->client)
        return -EINVAL;

    if (!dev->priv) {
        printf("ANX7688: no pins given (dev->priv)\n");
        return -EINVAL;
    }

    p->ready = false;
    p->pins = *(const struct ax_hdmi_bridge_priv *)dev->priv;

    ret = anx7688_setup_pins(p);
    if (ret)
        return ret;

    ret = anx7688_setup_clients(p, dev->client);
    if (ret) {
        printf("ANX7688: bus %u init failed: %s (%d)\n", dev->client->bus,
               anx7688_err_str(p, ret), ret);
        return ret;
    }

    ret = anx7688_hw_init(p);
    if (ret)
        return ret;

    p->ready = true;

    return 0;
}

static int anx7688_deinit(struct ax_hdmi_bridge_ctrl *c)
{
    struct anx7688_priv *p = c->priv;
    if (!p->ready)
        return anx7688_err(p, AX_I2C_ERR_INIT, AX_I3C_ERR_INIT);

    p->ready = false;

    return anx7688_power_off(p);
}

/* The chip has no soft reset: power-cycle it and bring the firmware up */
static int anx7688_reset(struct ax_hdmi_bridge_ctrl *c)
{
    struct anx7688_priv *p = c->priv;
    int ret;

    if (!p->ready)
        return anx7688_err(p, AX_I2C_ERR_INIT, AX_I3C_ERR_INIT);

    /*
     * Set the bus up again: on I3C another user of the bus (ax_i3c CLI) may
     * have taken the device slots since init()
     */
    ret = anx7688_setup_clients(p, &p->client[0]);
    if (ret)
        printf("ANX7688: bus %u init failed: %s (%d)\n",
               p->client[0].bus, anx7688_err_str(p, ret), ret);
    else
        ret = anx7688_hw_init(p);
    if (ret)
        p->ready = false;

    return ret;
}

static int anx7688_enable(struct ax_hdmi_bridge_ctrl *c)
{
    struct anx7688_priv *p = c->priv;
    if (!p->ready)
        return anx7688_err(p, AX_I2C_ERR_INIT, AX_I3C_ERR_INIT);

    return anx7688_update_bits(p, ANX7688_TCPC, ANX7688_REG_DISP_CTRL,
                               ANX7688_DISP_CTRL_DP_DIS, 0);
}

static int anx7688_disable(struct ax_hdmi_bridge_ctrl *c)
{
    struct anx7688_priv *p = c->priv;
    if (!p->ready)
        return anx7688_err(p, AX_I2C_ERR_INIT, AX_I3C_ERR_INIT);

    return anx7688_update_bits(p, ANX7688_TCPC, ANX7688_REG_DISP_CTRL,
                               ANX7688_DISP_CTRL_DP_DIS,
                               ANX7688_DISP_CTRL_DP_DIS);
}

static int anx7688_get_hpd(struct ax_hdmi_bridge_ctrl *c, bool *connected)
{
    struct anx7688_priv *p = c->priv;
    u8 disp = 0;
    int ret;

    if (!connected)
        return -EINVAL;

    if (!p->ready)
        return anx7688_err(p, AX_I2C_ERR_INIT, AX_I3C_ERR_INIT);

    if (!anx7688_has_hpd_pin(p)) {
        ret = anx7688_read(p, ANX7688_TCPC, ANX7688_REG_DISP_STATUS, &disp);
        if (ret)
            return ret;
    }

    ret = anx7688_hpd_state(p, disp);
    if (ret < 0)
        return ret;

    *connected = ret;
    return 0;
}

static int anx7688_get_status(struct ax_hdmi_bridge_ctrl *c, u32 *status)
{
    struct anx7688_priv *p = c->priv;
    u8 disp, ctrl;
    int ret, hpd;

    if (!status)
        return -EINVAL;

    if (!p->ready)
        return anx7688_err(p, AX_I2C_ERR_INIT, AX_I3C_ERR_INIT);

    ret = anx7688_read(p, ANX7688_TCPC, ANX7688_REG_DISP_STATUS, &disp);
    if (!ret)
        ret = anx7688_read(p, ANX7688_TCPC, ANX7688_REG_DISP_CTRL, &ctrl);
    if (ret)
        return ret;

    hpd = anx7688_hpd_state(p, disp);
    if (hpd < 0)
        return hpd;

    *status = 0;
    if (hpd)
        *status |= AX_BRIDGE_STATUS_HPD;
    if (disp & ANX7688_DISP_LINK_TRAINED)
        *status |= AX_BRIDGE_STATUS_LINK_UP;
    if (!(ctrl & ANX7688_DISP_CTRL_DP_DIS))
        *status |= AX_BRIDGE_STATUS_ENABLED;

    return 0;
}

static const struct ax_hdmi_bridge_ops anx7688_ops = {
    .reset = anx7688_reset,
    .init = anx7688_init,
    .deinit = anx7688_deinit,

    .enable = anx7688_enable,
    .disable = anx7688_disable,

    .get_hpd = anx7688_get_hpd,
    .get_status = anx7688_get_status,
};

const struct ax_hdmi_bridge_driver anx7688_driver = {
    .name = "anx7688",
    .ops = &anx7688_ops,
    .priv_size = sizeof(struct anx7688_priv),
};

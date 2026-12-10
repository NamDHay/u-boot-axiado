// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <asm/io.h>
#include <stdio.h>
#include <linux/delay.h>

#include "ax_diag.h"

#include "ax_i3c.h"
#include "ax_pinmux.h"

#include "cdns_i3c.h"

#define I3C_STATUS_TIMEOUT 10000
#define SYS_CLK 200000000 // 200Mhz
#define I3C_FREQ 2000000
#define I2C_FREQ 100000

#if defined(CONFIG_TARGET_MK)
#define CONFIG_MAX_I2C 4
static const ulong i3c_base[CONFIG_MAX_I2C] = {
    AX3000_CSR_BASE_ADRS_I3C0,
    AX3000_CSR_BASE_ADRS_I3C1,
    AX3000_CSR_BASE_ADRS_I3C2,
    AX3000_CSR_BASE_ADRS_I3C3,
};
#elif defined(CONFIG_AXIADO_AX3005)
#define CONFIG_MAX_I2C 33
static const ulong i3c_base[CONFIG_MAX_I2C] = {
    AX3000_CSR_BASE_ADRS_I2C_0,
    AX3000_CSR_BASE_ADRS_I2C_1,
    AX3000_CSR_BASE_ADRS_I2C_2,
    AX3000_CSR_BASE_ADRS_I2C_3,
    AX3000_CSR_BASE_ADRS_I2C_4,
    AX3000_CSR_BASE_ADRS_I2C_5,
    AX3000_CSR_BASE_ADRS_I2C_6,
    AX3000_CSR_BASE_ADRS_I2C_7,
    AX3000_CSR_BASE_ADRS_I2C_8,
    AX3000_CSR_BASE_ADRS_I2C_9,
    AX3000_CSR_BASE_ADRS_I2C_10,
    AX3000_CSR_BASE_ADRS_I2C_11,
    AX3000_CSR_BASE_ADRS_I2C_12,
    AX3000_CSR_BASE_ADRS_I2C_13,
    AX3000_CSR_BASE_ADRS_I2C_14,
    AX3000_CSR_BASE_ADRS_I2C_15,
    AX3000_CSR_BASE_ADRS_I2C,
    AX3000_CSR_BASE_ADRS_I2C_17,
    AX3000_CSR_BASE_ADRS_I2C_18,
    AX3000_CSR_BASE_ADRS_I2C_19,
    AX3000_CSR_BASE_ADRS_I2C_20,
    AX3000_CSR_BASE_ADRS_I2C_21,
    AX3000_CSR_BASE_ADRS_I2C_22,
    AX3000_CSR_BASE_ADRS_I2C_23,
    AX3000_CSR_BASE_ADRS_I2C_24,
    AX3000_CSR_BASE_ADRS_I2C_25,
    AX3000_CSR_BASE_ADRS_I2C_26,
    AX3000_CSR_BASE_ADRS_I2C_27,
    AX3000_CSR_BASE_ADRS_I2C_28,
    AX3000_CSR_BASE_ADRS_I2C_29,
    AX3000_CSR_BASE_ADRS_I2C_30,
    AX3000_CSR_BASE_ADRS_I2C_31,
    AX3000_CSR_BASE_ADRS_I2C_32,
};
#elif defined(CONFIG_AXIADO_AX3000)
#define CONFIG_MAX_I2C   16
static const ulong i3c_base[CONFIG_MAX_I2C] = {
    AX3000_CSR_BASE_ADRS_I2C_0,
    AX3000_CSR_BASE_ADRS_I2C_1,
    AX3000_CSR_BASE_ADRS_I2C_2,
    AX3000_CSR_BASE_ADRS_I2C_3,
    AX3000_CSR_BASE_ADRS_I2C_4,
    AX3000_CSR_BASE_ADRS_I2C_5,
    AX3000_CSR_BASE_ADRS_I2C_6,
    AX3000_CSR_BASE_ADRS_I2C_7,
    AX3000_CSR_BASE_ADRS_I2C_8,
    AX3000_CSR_BASE_ADRS_I2C_9,
    AX3000_CSR_BASE_ADRS_I2C_10,
    AX3000_CSR_BASE_ADRS_I2C_11,
    AX3000_CSR_BASE_ADRS_I2C_12,
    AX3000_CSR_BASE_ADRS_I2C_13,
    AX3000_CSR_BASE_ADRS_I2C_14,
    AX3000_CSR_BASE_ADRS_I2C_15,
};
#endif

static u32 cdns_i3c_wait(uint bus, u32 mask)
{
    void __iomem *base = (void __iomem *)i3c_base[bus];
	int timeout, int_status;

	for (timeout = 0; timeout < I3C_STATUS_TIMEOUT; timeout++) {
		int_status = readl(base + MST_STATUS0);
		if (int_status & mask)
			break;
		udelay(1);
	}

	/* Clear interrupt status flags */
    int_status = readl(base + MST_STATUS0);

	return int_status & mask;
}

static inline void cdns_i3c_writel_fifo(void __iomem *addr,
                                        const void *buf,
                                        int nbytes)
{
    const u8 *data = buf;
    u32 tmp;
    int words;

    words = nbytes / sizeof(u32);

    while (words--) {
        memcpy(&tmp, data, sizeof(tmp));
        writel(tmp, addr);
        data += sizeof(tmp);
    }

    if (nbytes & 3) {
        tmp = 0;
        memcpy(&tmp, data, nbytes & 3);
        writel(tmp, addr);
    }
}

static inline void cdns_i3c_readl_fifo(const void __iomem *addr,
                                       void *buf,
                                       int nbytes)
{
    u8 *data = buf;
    u32 tmp;
    int words;

    words = nbytes / sizeof(u32);

    while (words--) {
        tmp = readl(addr);
        memcpy(data, &tmp, sizeof(tmp));
        data += sizeof(tmp);
    }

    if (nbytes & 3) {
        tmp = readl(addr);
        memcpy(data, &tmp, nbytes & 3);
    }
}

static void cdns_i3c_flush_queue(uint bus)
{
    void __iomem *base = (void __iomem *)i3c_base[bus];
	clrbits_le32(base + CTRL, CTRL_DEV_EN); /* disable controller */
    writel(FLUSH_CMD_RESP |
            FLUSH_RX_FIFO |
            FLUSH_TX_FIFO |
            FLUSH_CMD_FIFO,
            base + FLUSH_CTRL);
	readl(base + CMDR);
	setbits_le32(base + CTRL, CTRL_DEV_EN); /* enable controller */
}

static int cdns_i3c_cmdr_err(u32 cmd_err)
{
    switch (cmd_err) {
    case CMDR_NACK_RESP:
        return -AX_I3C_ERR_NACK;
    case CMDR_DDR_PARITY_ERROR:
        return -AX_I3C_ERR_PARITY;
    case CMDR_DDR_RX_FIFO_OVF:
    case CMDR_DDR_TX_FIFO_UNF:
        return -AX_I3C_ERR_FIFO;
    case CMDR_INVALID_DA:
        return -AX_I3C_ERR_INVALID_PARAM;
    default:
        return -AX_I3C_ERR_BUS;
    }
}

static int cdns_i3c_cmdr_check_status(u8 bus)
{
    void __iomem *base = (void __iomem *)i3c_base[bus];
    u32 cmdr, cmd_id, cmd_err, xfer_byte;
    u32 mst_stt_val;

    mst_stt_val = readl(base + MST_STATUS0);
    while (!(mst_stt_val & MST_STATUS0_CMDR_EMP)) {
        cmdr =  readl(base + CMDR);

        cmd_id = CMDR_CMDID(cmdr);
        cmd_err = CMDR_ERROR(cmdr);
        xfer_byte = CMDR_XFER_BYTES(cmdr);

        if (cmd_err) {
            pr_err("====> CMD %X has "
                    "ERROR - ERROR "
                    "value: %X\n",
                    cmd_id, cmd_err);
            pr_err("Bytes transfer: "
                    "%d\n",
                    xfer_byte);
            return cdns_i3c_cmdr_err(cmd_err);
        }
        mst_stt_val = readl(base + MST_STATUS0);
    }
    return 0;
}

static int cdns_i3c_submit_cmd(u8 bus,
                               u32 cmd0,
                               u32 cmd1)
{
    void __iomem *base;
    int ret;

    base = (void __iomem *)i3c_base[bus];

    writel(cmd1, base + CMD1_FIFO);
    writel(cmd0, base + CMD0_FIFO);

    setbits_le32(base + CTRL, CTRL_MCS);

    mdelay(50);
    ret = cdns_i3c_wait(bus, MST_STATUS0_IDLE);
    if (!(ret & (MST_STATUS0_IDLE))) {
        return -AX_I3C_ERR_TIMEOUT;
    }

    return cdns_i3c_cmdr_check_status(bus);
}

static int cdns_i3c_check_bus(const struct ax_i3c_bus *bus)
{
    if (!bus || bus->id < 0 || bus->id >= CONFIG_MAX_I2C)
        return -AX_I3C_ERR_INVALID_PARAM;

    return 0;
}

static int cdns_i3c_check_slot(u8 slot)
{
    /* Slot 0 is the controller itself */
    if (!slot || slot > I3C_BUS_MAX_DEVS)
        return -AX_I3C_ERR_INVALID_PARAM;

    return 0;
}

/* CTRL bus mode field for bus->mode */
static u32 cdns_i3c_ctrl_mode(const struct ax_i3c_bus *bus)
{
    switch (bus->mode) {
    case I3C_BUS_MODE_PURE:
        return CTRL_PURE_BUS_MODE;
    case I3C_BUS_MODE_MIXED_FAST:
    case I3C_BUS_MODE_MIXED_LIMITED:
        return CTRL_MIXED_FAST_BUS_MODE;
    case I3C_BUS_MODE_MIXED_SLOW:
    default:
        return CTRL_MIXED_SLOW_BUS_MODE;
    }
}

static int cdns_i3c_init_clock(uint bus,
                               uint32_t i2c_freq,
                               uint32_t i3c_freq)
{
    void __iomem *base;
    uint32_t sysclk_rate = SYS_CLK;
    uint32_t pres;
    uint32_t prescl0;
    uint32_t prescl1;
    uint32_t pres_step;
    uint32_t ncycles;
    uint32_t actual_i2c_freq;
    uint32_t actual_i3c_freq;

    if (bus >= CONFIG_MAX_I2C)
        return -AX_I3C_ERR_INVALID_PARAM;

    if (!i2c_freq || !i3c_freq)
        return -AX_I3C_ERR_INVALID_PARAM;

    base = (void __iomem *)i3c_base[bus];

    /* Disable controller before changing clock configuration. */
    clrbits_le32(base + CTRL, CTRL_DEV_EN);

    /*
     * Calculate I3C prescaler
     * SCL = SYS_CLK / ((pres + 1) * 4)
     */
    pres = DIV_ROUND_UP(sysclk_rate, i3c_freq * 4) - 1;
    if (pres > PRESCL_CTRL0_I3C_MAX)
        return -AX_I3C_ERR_INVALID_PARAM;

    actual_i3c_freq =
        sysclk_rate / ((pres + 1) * 4);

    prescl0 = PRESCL_CTRL0_I3C(pres);

    /*
     * Calculate I2C prescaler
     * SCL = SYS_CLK / ((pres + 1) * 5)
     */
    pres = (sysclk_rate / (i2c_freq * 5)) - 1;

    if (pres > PRESCL_CTRL0_I2C_MAX)
        return -AX_I3C_ERR_INVALID_PARAM;

    actual_i2c_freq =
        sysclk_rate / ((pres + 1) * 5);

    prescl0 |= PRESCL_CTRL0_I2C(pres);

    /*
     * Program PRESCL_CTRL0.
     */
    writel(prescl0, base + PRESCL_CTRL0);

    /*
     * Calculate I3C Open-Drain LOW timing
     * pres_step = duration of one prescaler clock step in ns
     * pres_step = 1e9 / (actual_i3c_freq * 4)
     * ncycles = ceil(TLOW_OD_MIN / pres_step) - 2
     * ---------------------------------------------------------
     */
    pres_step = 1000000000U /
                (actual_i3c_freq * 4);

    ncycles = DIV_ROUND_UP(I3C_BUS_TLOW_OD_MIN_NS,
                           pres_step) - 2;

    if (ncycles < 0)
        ncycles = 0;

    prescl1 = PRESCL_CTRL1_OD_LOW(ncycles);

    writel(prescl1, base + PRESCL_CTRL1);

    /* Enable controller again. */
    setbits_le32(base + CTRL, CTRL_DEV_EN);

    return 0;
}

static int cdns_i3c_bus_init(struct ax_i3c_bus *i3c_bus)
{
    int ret;
    char name[8];
    void __iomem *base;
    uint bus;

    ret = cdns_i3c_check_bus(i3c_bus);
    if (ret)
        return ret;

    if (i3c_bus->mode > I3C_BUS_MODE_MIXED_SLOW)
        return -AX_I3C_ERR_INVALID_PARAM;

    bus = i3c_bus->id;

    if (!i3c_bus->scl_rate.i3c)
        i3c_bus->scl_rate.i3c = I3C_FREQ;
    if (!i3c_bus->scl_rate.i2c)
        i3c_bus->scl_rate.i2c = I2C_FREQ;

    base = (void __iomem *)i3c_base[bus];
    snprintf(name, sizeof(name), "I3C%u", bus);

    /* Request bypass mode and Pin mux */
    ax_pinmux_set_state(name);
    
	if (readl(base + DEV_ID) != DEV_ID_I3C_MASTER) {
        printf("%s:%p %x\n", name, base, readl(base + DEV_ID));
		return -AX_I3C_ERR_INIT;
	}

    clrbits_le32(base + CTRL, CTRL_DEV_EN);

	/* init base config */
	/* Set MST_IDR and SLV_IDR */
	writel(MST_IDR_SET, base + MST_IDR);
	writel(SLV_IDR_SET, base + SLV_IDR);

	/*
	 * QUIRK: The AX3000-i3c controller may generate spurious IBI
	 * interrupts when standard I2C devices (which do not
	 * support IBI) are connected to the bus.
	 *
	 * Handling these unexpected IBIs can lead to a driver crash.
	 * To avoid this, disable IBIR handling entirely for this
	 * controller variant.
	 */
	writel(IBIR_THR(1), base + CMD_IBI_THR_CTRL);
    writel(MST_INT_IBIR_THR, base + MST_IER);

    writel(DEVS_CTRL_DEV_CLR_ALL, base + DEVS_CTRL);
    memset(i3c_bus->addrslots, 0, sizeof(i3c_bus->addrslots));

    /* Enable MST_IER */
    writel(MST_IER_ENABLE, base + MST_IER);

    ret = cdns_i3c_init_clock(bus, i3c_bus->scl_rate.i2c,
                              i3c_bus->scl_rate.i3c);
    if (ret) {
        printf("%s: cannot set SCL rates i3c=%lu Hz i2c=%lu Hz\n", name,
               i3c_bus->scl_rate.i3c, i3c_bus->scl_rate.i2c);
        return ret;
    }

    writel(FLUSH_CMD_RESP |
            FLUSH_RX_FIFO |
            FLUSH_TX_FIFO |
            FLUSH_CMD_FIFO,
            base + FLUSH_CTRL);
	readl(base + CMDR);

    clrsetbits_le32(base + CTRL, CTRL_BUS_MODE_MASK,
                    CTRL_MCS_EN | cdns_i3c_ctrl_mode(i3c_bus));

    setbits_le32(base + CTRL, CTRL_DEV_EN);

    return 0;
}

static u8 prepare_dev_addr(uint8_t slave_address_7bit)
{
    /* Ensure the input is a 7-bit value */
    uint8_t bits_7_to_1 = slave_address_7bit & 0x7F;

    /* XOR all bits from 7 to 1 */
    uint8_t parity = 0;
    for (int i = 0; i < 7; i++) {
        parity ^= (bits_7_to_1 >> i) & 0x1;
    }

    /* Invert the parity (XOR -> XNOR) to
     * calculate bit 0 */
    uint8_t bit_0 = ~parity & 0x1;

    /* Append the parity bit as bit 0 to the
     * original 7-bit address */
    uint8_t address_8bit = (bits_7_to_1 << 1) | bit_0;

    return address_8bit;
}

/* Mark the address held by an active @slot as free again */
static void cdns_i3c_release_slot_addr(struct ax_i3c_bus *i3c_bus, u8 slot)
{
    void __iomem *base = (void __iomem *)i3c_base[i3c_bus->id];
    u8 addr;

    if (!(readl(base + DEVS_CTRL) & DEVS_CTRL_DEV_ACTIVE(slot)))
        return;

    /* DEV_ID_RR0 holds {addr[6:0], parity}, see prepare_dev_addr() */
    addr = (readl(base + DEV_ID_RR0(slot)) >> 1) & I2C_MAX_ADDR;
    ax_i3c_bus_set_addr_slot_status(i3c_bus, addr, AX_I3C_ADDR_SLOT_FREE);
}

static int cdns_i3c_attach_i2c_dev(struct ax_i3c_bus *i3c_bus, u8 slv_addr, u8 slot)
{
    void __iomem *base;
    int ret;

    ret = cdns_i3c_check_bus(i3c_bus);
    if (!ret)
        ret = cdns_i3c_check_slot(slot);
    if (ret)
        return ret;
    if (slv_addr > I2C_MAX_ADDR)
        return -AX_I3C_ERR_INVALID_PARAM;

    base = (void __iomem *)i3c_base[i3c_bus->id];

    cdns_i3c_release_slot_addr(i3c_bus, slot);

    clrbits_le32(base + CTRL, CTRL_DEV_EN); /* dis controller before edit RR */

    writel((u32)prepare_dev_addr(slv_addr), base + DEV_ID_RR0(slot));

    writel(readl(base + DEVS_CTRL) |
           DEVS_CTRL_DEV_ACTIVE(slot),
           base + DEVS_CTRL);

    setbits_le32(base + CTRL, CTRL_DEV_EN); /* enable controller */

    ax_i3c_bus_set_addr_slot_status(i3c_bus, slv_addr, AX_I3C_ADDR_SLOT_I2C_DEV);

    return 0;
}

static int cdns_i3c_detach_i2c_dev(struct ax_i3c_bus *i3c_bus, u8 slot)
{
    void __iomem *base;
    int ret;

    ret = cdns_i3c_check_bus(i3c_bus);
    if (!ret)
        ret = cdns_i3c_check_slot(slot);
    if (ret)
        return ret;

    base = (void __iomem *)i3c_base[i3c_bus->id];

    cdns_i3c_release_slot_addr(i3c_bus, slot);

    clrbits_le32(base + CTRL, CTRL_DEV_EN); /* dis controller before edit RR */

    writel(readl(base + DEVS_CTRL) |
           DEVS_CTRL_DEV_CLR(slot),
           base + DEVS_CTRL);

    setbits_le32(base + CTRL, CTRL_DEV_EN); /* enable controller */
    return 0;
}

static int cdns_i3c_read(struct ax_i3c_bus *i3c_bus, uint slv_addr, uint reg, uint len, u8 *buf)
{
    void __iomem *base;
    u32 cmd0, cmd1;
    uint bus;
    int ret;

    if (cdns_i3c_check_bus(i3c_bus) || !buf || !len)
        return -AX_I3C_ERR_INVALID_PARAM;

    bus = i3c_bus->id;

    base = (void __iomem *)i3c_base[bus];

    ret = cdns_i3c_wait(bus, MST_STATUS0_IDLE);
    if (!(ret & (MST_STATUS0_IDLE))) {
        return -AX_I3C_ERR_TIMEOUT;
    }
    cdns_i3c_flush_queue(bus);

    /* Do we need this ? */
    clrsetbits_le32(base + CTRL, CTRL_BUS_MODE_MASK,
                    CTRL_MCS_EN | cdns_i3c_ctrl_mode(i3c_bus));

    cmd0 = CMD0_FIFO_DEV_ADDR(slv_addr) | CMD0_FIFO_PL_LEN(len) | CMD0_FIFO_RNW;
    cmd1 = CMD1_FIFO_CMDID(0xCB) | reg;

    ret = cdns_i3c_submit_cmd(bus, cmd0, cmd1);
    if (ret)
        goto out;

    cdns_i3c_readl_fifo(base + RX_FIFO, buf, len);

out:
    cdns_i3c_flush_queue(bus);

    return ret;
}

static int cdns_i3c_write(struct ax_i3c_bus *i3c_bus, uint slv_addr, uint reg, uint len, u8 *buf)
{
    void __iomem *base;
    u32 cmd0, cmd1;
    uint bus;
    int ret;

    if (cdns_i3c_check_bus(i3c_bus) || !buf || !len)
        return -AX_I3C_ERR_INVALID_PARAM;

    bus = i3c_bus->id;

    base = (void __iomem *)i3c_base[bus];

    ret = cdns_i3c_wait(bus, MST_STATUS0_IDLE);
    if (!(ret & (MST_STATUS0_IDLE))) {
        return -AX_I3C_ERR_TIMEOUT;
    }
    cdns_i3c_flush_queue(bus);

    /* Do we need this ? */
    clrsetbits_le32(base + CTRL, CTRL_BUS_MODE_MASK,
                    CTRL_MCS_EN | cdns_i3c_ctrl_mode(i3c_bus));

    cdns_i3c_writel_fifo(base + TX_FIFO, buf, len);

    cmd0 = CMD0_FIFO_DEV_ADDR(slv_addr) | CMD0_FIFO_PL_LEN(len);  
    cmd1 = CMD1_FIFO_CMDID(0xCD) | reg;

    ret = cdns_i3c_submit_cmd(bus, cmd0, cmd1);

    cdns_i3c_flush_queue(bus);

    return ret;
}


struct ax_i3c_ops i3c = {
    .bus_init = cdns_i3c_bus_init,
    .attach_dev = cdns_i3c_attach_i2c_dev,
    .detach_dev = cdns_i3c_detach_i2c_dev,
    .read = cdns_i3c_read,
    .write = cdns_i3c_write,
};


// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>
#include <malloc.h>
#include <mmc.h>
#include <asm/io.h>
#include <asm/cache.h>
#include <cpu_func.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <time.h>

#include "ax_diag.h"
#include "ax_emmc.h"
#include "arasan_sdhci_reg.h"

/*
 * shortcut: fixed limit, the spec allows 300 ms x TRIM_MULT per erase group. Raise
 * it if a large range times out on a slow device.
 */
#define EMMC_TRIM_TIMEOUT_MS    60000

/*
 * Device status (R1) errors of an erase: address out of range, erase sequence,
 * erase parameter, WP violation, controller, generic, WP blocks skipped,
 * sequence reset
 */
#define EMMC_R1_ERASE_ERRORS    (BIT(31) | BIT(28) | BIT(27) | BIT(26) | \
                                 BIT(20) | BIT(19) | BIT(15) | BIT(13))
#define EMMC_R1_STATE(r1)       (((r1) >> 9) & 0xf)
#define EMMC_R1_STATE_TRAN      4

static int arasan_emmc_probe(struct ax_emmc_ctrl *c)
{
    struct arasan_emmc_ctrl_t *emmc = c->priv;

    emmc->phy_base = c->base2;
    emmc->reg_base = c->base;
    emmc->version = 1;

    return 0;
}

/*
 * ADMA descriptor table. The controller fetches it from DRAM, so it must not
 * live on the stack (cache maintenance would hit neighbouring stack data) and
 * it must be cache-line aligned so it can be flushed on its own.
 */
static struct desp_t adma_table __aligned(ARCH_DMA_MINALIGN);

/* Round [buf, buf + len) out to whole cache lines */
static void emmc_cache_range(const void *buf, size_t len,
        unsigned long *start, unsigned long *end)
{
    *start = rounddown((unsigned long)buf, ARCH_DMA_MINALIGN);
    *end = roundup((unsigned long)buf + len, ARCH_DMA_MINALIGN);
}

/* CPU -> device: write dirty lines back to DRAM before DMA reads them */
static void emmc_dma_flush(const void *buf, size_t len)
{
    unsigned long start, end;

    emmc_cache_range(buf, len, &start, &end);
    flush_dcache_range(start, end);
}

/* device -> CPU: drop stale lines so the CPU sees what DMA wrote */
static void emmc_dma_invalidate(void *buf, size_t len)
{
    unsigned long start, end;

    emmc_cache_range(buf, len, &start, &end);
    invalidate_dcache_range(start, end);
}

static int arasan_emmc_phy_init(struct arasan_emmc_ctrl_t *emmc)
{
	uint32_t val;
	int timedout = 0;

	/* Enable RETB and RTRIM in PHY_CTRL_1 */
	val = arasan_reg_read32(emmc->phy_base, AX_EMMC_PHY_CTRL_1);
	arasan_reg_write32(emmc->phy_base, AX_EMMC_PHY_CTRL_1,
			    val | AX_EMMC_PHY_RETB_ENBL | AX_EMMC_PHY_RTRIM_EN);

	/* Enable PDB in PHY_CTRL_3 */
	val = arasan_reg_read32(emmc->phy_base, AX_EMMC_PHY_CTRL_3);
	arasan_reg_write32(emmc->phy_base, AX_EMMC_PHY_CTRL_3,
			    val | AX_EMMC_PHY_PDB_ENBL);

	/* Wait for calibration to complete (max 3000 ms) */
	while (1) {
		mdelay(MILLISECOND_1);

		if (arasan_reg_read32(emmc->phy_base, AX_EMMC_PHY_STATUS) &
		    AX_EMMC_PHY_CALDONE_MASK)
			break;

		if (timedout == AX_EMMC_PHY_LOOP_TIMEOUT) {
			printf(
				"eMMC-PHY: CALDONE_MASK bit is not cleared.\n");
			return -ETIMEDOUT;
		}
		timedout++;
	}

	/* Enable REN and PU for all data lines and CMD in PHY_CTRL_1 */
	val = arasan_reg_read32(emmc->phy_base, AX_EMMC_PHY_CTRL_1);
	arasan_reg_write32(emmc->phy_base, AX_EMMC_PHY_CTRL_1,
			    val | AX_EMMC_PHY_REN_CMD_EN |
				    AX_EMMC_PHY_PU_CMD_EN_NEW);

	/* Enable REN_STRB in PHY_CTRL_2 */
	val = arasan_reg_read32(emmc->phy_base, AX_EMMC_PHY_CTRL_2);

	/* Try to enable open drain data pin */
	arasan_reg_write32(emmc->phy_base, AX_EMMC_PHY_CTRL_2,
			    val | AX_EMMC_PHY_REN_STRB);

	/* Enable MAX_CLK buffers in PHY_CTRL_3 */
	val = arasan_reg_read32(emmc->phy_base, AX_EMMC_PHY_CTRL_3);
	arasan_reg_write32(emmc->phy_base, AX_EMMC_PHY_CTRL_3,
			    val | AX_EMMC_PHY_MAX_CLK_BUF0 |
				    AX_EMMC_PHY_MAX_CLK_BUF1 |
				    AX_EMMC_PHY_MAX_CLK_BUF2);

	/* Configure clock multiplier in CAP_REG_IN_S1_MSB */

	arasan_reg_write32(emmc->phy_base, AX_EMMC_PHY_CAP_REG_IN_S1_MSB,
			    AX_EMMC_PHY_CAP_REG_IN_S1_MSB_CLK_MULTIPLIER);

	/* Enable RX and TX clock delay selection in PHY_CTRL_3 */
	val = arasan_reg_read32(emmc->phy_base, AX_EMMC_PHY_CTRL_3);
	arasan_reg_write32(emmc->phy_base, AX_EMMC_PHY_CTRL_3,
			    val | AX_EMMC_PHY_SEL_DLY_RXCLK |
				    AX_EMMC_PHY_SEL_DLY_TXCLK);

	return 0;
}

/* API to initialize the eMMC device, see ax_emmc_api.h for more details */
static int arasan_emmc_device_init(struct arasan_emmc_ctrl_t *emmc)
{
	int status = 0;
	uint32_t temp = 0;
	uint32_t ocr = 0;
	uint32_t delay_loop_count = 0;

	if (EMMC_CHECK_VALID(emmc)) {
		printf("eMMC parameter address is invalid.\n");
		printf("eMMC init aborted. emmc: 0x%8p.\n",
			   emmc->reg_base);
		return -EINVAL;
	}

	/* Issue CMD0 with argument 0xF0F0F0F0 for device enter into pre IDLE state */
	status = sd_issue_command(emmc, 0, 0, AX_EMMC_PRE_IDLE_STATE, 0);
	if (status) {
		printf(
			"eMMC CMD0 Pre IDLE state transfer failed Status: %d\n",
			status);
		return status;
	}

	/* Issue CMD0 with argument 0 to reset device to IDLE state */
	status = sd_issue_command(emmc, 0, 0, 0, 0);
	if (status) {
		printf("eMMC CMD0 transfer failed Status: %d\n", status);
		return status;
	}
	ocr = AX_EMMC_ARG1_HIGH_VTG_OCR;

	delay_loop_count = DELAY_LOOP_COUNT;
	/* Issue CMD1 with R3,R4 response type
	 * Send OCR[Operations condition] to support high capacity and high voltage window
	 */
	do {
		status = sd_issue_command(emmc, 0x0, 0x0, ocr,
					  (AX_EMMC_CMDTM_CMD1 |
					   AX_EMMC_CMDTM_RESPONSE_R3R4));
		if (status) {
			printf("eMMC CMD1 transfer failed Status: %d\n",
				   status);
			return status;
		}
		temp = arasan_reg_read32(emmc->reg_base, 0x10);
		ocr = temp;
		mdelay(MILLISECOND_1);
	} while ((--delay_loop_count > 0) &&
		 ((temp & AX_EMMC_CARD_PWR_UP) == 0x0));
	if (delay_loop_count == 0) {
		printf("Timeout : EMMC card power up status not set \n");
		return -ETIMEDOUT;
	}
	/* Issue CMD2 to ask device to send CID[R2 response] */
	status = sd_issue_command(emmc, 0x0, 0x0, 0x0,
				  (AX_EMMC_CMDTM_CMD2 |
				   AX_EMMC_CMDTM_RESPONSE_R2));
	if (status) {
		printf("eMMC CMD2 transfer failed Status: %d\n", status);
		return status;
	}

	/* Issue CMD3 to assign relative address to device[R1 response] */
	status = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_ARG1_RELATIVE_ADDR,
				  (AX_EMMC_CMDTM_CMD3 |
				   AX_EMMC_CMDTM_RESPONSE_R1));
	if (status) {
		printf("eMMC CMD3 transfer failed Status: %d\n", status);
		return status;
	}

	/* Issue CMD9 with R2 response type ,Transfer block size 512bytes and 1block is sent */
	status = sd_issue_command(
		emmc, 0x0, (AX_EMMC_1BLOCK | AX_EMMC_BLOCK_SIZE),
		AX_EMMC_ARG1_RELATIVE_ADDR,
		(AX_EMMC_CMDTM_CMD9 | AX_EMMC_CMDTM_RESPONSE_R2));
	if (status) {
		printf("eMMC CMD9 transfer failed Status: %d\n", status);
		return status;
	}

	/* Issue CMD7 to select the card */
	status = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_ARG1_RELATIVE_ADDR,
				  (AX_EMMC_CMDTM_CMD7 |
				   AX_EMMC_CMDTM_RESPONSE_R1));
	if (status) {
		printf("eMMC CMD7 transfer failed Status: %d\n", status);
		return status;
	}

	// Polling CDM13 for TRANSFER state
	do {
		status = sd_issue_command(
			emmc, 0x0, 0x0, AX_EMMC_ARG1_RELATIVE_ADDR,
			(AX_EMMC_CMDTM_CMD13 | AX_EMMC_CMDTM_RESPONSE_R1));
		if (status != 0) {
			printf("eMMC CMD13 transfer failed Status: %d\n",
				   status);
			return status;
		}
		temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_RESP0);

		/* READY_FOR_DATA (bit 8) must be 1 and CURRENT_STATE (bits [12:9]) must be TRAN (4) */
		if ((temp & (1 << 8)) && (((temp >> 9) & 0xF) == 4)) {
			return 0;
		}
		mdelay(MILLISECOND_1);
	} while (--delay_loop_count > 0);

	if (delay_loop_count == 0) {
		printf("Timeout: Card did not return to TRAN state\r\n");
		return -ETIMEDOUT;
	}

	return status;
}

/* API to initialize the eMMC controller, see ax_emmc_api.h for more details */
static int arasan_emmc_controller_init(struct arasan_emmc_ctrl_t *emmc,
				  uint32_t clock_frequency)
{
	uint32_t temp = 0;
	uint32_t delay_loop_count = 0;

	if (EMMC_CHECK_VALID(emmc)) {
		printf("eMMC parameter address is invalid.\n");
		printf("eMMC init aborted. emmc: 0x%8p.\n",
			   emmc->reg_base);
		return -EINVAL;
	}

	arasan_reg_write32(emmc->reg_base, AX_EMMC_IRPT_STATUS,
			    AX_EMMC_IRPT_STATUS_CARD_EN);
	arasan_reg_write32(emmc->reg_base, AX_EMMC_IRPT_SIGNAL,
			    AX_EMMC_IRPT_STATUS_CARD_EN);

	/* Reset the eMMC controller */
	temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL1);

	arasan_reg_write32(emmc->reg_base, AX_EMMC_CONTROL1,
			    temp | AX_EMMC_CONTROL1_SW_RESET);
	/* Added basic timeout logic */
	delay_loop_count = DELAY_LOOP_COUNT;
	do {
		temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL1) &
		       AX_EMMC_CONTROL1_SW_RESET;
		mdelay(MILLISECOND_1);
	} while ((--delay_loop_count > 0) &&
		 (temp == AX_EMMC_CONTROL1_SW_RESET));
	if (delay_loop_count == 0) {
		printf("Timeout : Software reset is not done\n");
		return -ETIMEDOUT;
	}

	/* Select SD Bus Voltage to 1.8 V */
	temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL0);

	temp = temp & AX_EMMC_CONTROL0_BUS_VTG_MASK;
	temp = temp |
	       (AX_EMMC_CONTROL0_BUS_VTG_1V8 | AX_EMMC_CONTROL0_BUS_8BIT);
	arasan_reg_write32(emmc->reg_base, AX_EMMC_CONTROL0, temp);
	/* Enable auto clock gate */
	arasan_reg_write32(emmc->reg_base, AX_EMMC_VENDOR,
			    AX_EMMC_VENDOR_AUTO_CLK_GATE);

	/* Enable internal clock and wait until it is stable */
	temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL1);

	printf("Set clock frequency and Internal clock enable\n");
	temp = ((temp & AX_EMMC_CONTROL1_INT_CLK_EN_MASK) | clock_frequency |
		AX_EMMC_CONTROL1_DATA_TOUT);
	arasan_reg_write32(emmc->reg_base, AX_EMMC_CONTROL1, temp);
	delay_loop_count = DELAY_LOOP_COUNT;
	do {
		temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL1);
		temp = temp & AX_EMMC_CONTROL1_INT_CLK_STABLE;
		mdelay(MILLISECOND_1);
	} while ((--delay_loop_count > 0) && (temp == 0x00000000));
	if (delay_loop_count == 0) {
		printf(
			"Timeout : Unable to reach internal clock stable state\n");
		return -ETIMEDOUT;
	}

	arasan_reg_write32(
		emmc->reg_base, AX_EMMC_CONTROL1,
		(arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL1) |
		 AX_EMMC_CONTROL1_SD_CLK_EN));

	/*Interrupt enable */
	arasan_reg_write32(emmc->reg_base, AX_EMMC_IRPT_STATUS,
			    AX_EMMC_IRPT_STATUS_EN);
	arasan_reg_write32(emmc->reg_base, AX_EMMC_IRPT_SIGNAL,
			    AX_EMMC_IRPT_STATUS_EN);

	return 0;
}

/* API to initialize the eMMC controller, see ax_emmc_api.h for more details */
static int arasan_emmc_init(struct ax_emmc_ctrl *c)
{
    struct arasan_emmc_ctrl_t *emmc = c->priv;
	int status = 0;

	status = arasan_emmc_phy_init(emmc);
	if (status) {
		printf("eMMC PHY init failed\n");
		return status;
	}
	status = arasan_emmc_controller_init(emmc, AX_EMMC_CONTROL1_INT_CLK_400K_EN);
	if (status) {
		printf("eMMC controller init failed\n");
		return status;
	}
	status = arasan_emmc_device_init(emmc);
	if (status) {
		printf("eMMC device init failed\n");
		return status;
	}
	return 0;
}

static void arasan_sdhci_dma_select(struct arasan_emmc_ctrl_t *emmc, u32 dma_mode)
{
    u32 reg;
    reg = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL0);
    reg &= ~(0x18); /* clear bit [4:3] */
    reg |= (dma_mode & 0x18); /* set new DMA mode */
    arasan_reg_write32(emmc->reg_base, AX_EMMC_CONTROL0, reg);
}

static int arasan_emmc_set_transfer(struct ax_emmc_ctrl *c, emmc_tranfer_mode trans_mode)
{
    struct arasan_emmc_ctrl_t *emmc = c->priv;

    switch (trans_mode) {
        case EMMC_PIO:
            break;
        case EMMC_SDMA:
            arasan_sdhci_dma_select(emmc, AX_EMMC_CONTROL0_DMA_SDMA); // Configure Host Controller to SDMA mode
            break;
        case EMMC_ADMA:
            arasan_sdhci_dma_select(emmc, AX_EMMC_CONTROL0_DMA_ADMA2_32BIT); // Configure Host Controller to ADMA mode
            break;
    }
    emmc->trans_mode = trans_mode;

    return 0;
}

static int arasan_emmc_reset(struct ax_emmc_ctrl *c)
{
    struct arasan_emmc_ctrl_t *emmc;
    uint32_t delay_loop_count = 0;
    uint32_t temp = 0;

    emmc = c->priv;

    if (EMMC_CHECK_VALID(emmc)) {
        printf("eMMC parameter address is invalid.\n");
        printf("eMMC deinit aborted. emmc: 0x%8p.\n",
                emmc->reg_base);
        return -EINVAL;
    }

    printf("software reset\n");
    /* Reset the eMMC controller */
    temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL1);
    temp |= AX_EMMC_CONTROL1_SW_RESET;
    arasan_reg_write32(emmc->reg_base, AX_EMMC_CONTROL1, temp);

    /* Added basic timeout logic */
    printf("Wait software reset done\n");
    delay_loop_count = DELAY_LOOP_COUNT;
    do {
        temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL1) &
            AX_EMMC_CONTROL1_SW_RESET;
        mdelay(MILLISECOND_1);
    } while ((--delay_loop_count > 0) &&
            (temp == AX_EMMC_CONTROL1_SW_RESET));
    if (delay_loop_count == 0) {
        printf("Timeout : Software reset is not done\n");
        return -ETIMEDOUT;
    }
    printf("eMMC device moved to IDEL state\n");

    return 0;
}

static int arasan_emmc_set_speed(struct ax_emmc_ctrl *c, emmc_speed_mode_t speed_mode)
{
    int ret;
    struct arasan_emmc_ctrl_t *emmc = c->priv;

    emmc->sdclk_freq_select = 0x1; /* Clock div = 2, SDCLK = 100MHz */
    ret = emmc_set_speed_mode(emmc, speed_mode);

    return 0;
}

static int arasan_emmc_set_bus_width(struct ax_emmc_ctrl *c, emmc_bus_width_t bus_width)
{
    struct arasan_emmc_ctrl_t *emmc = c->priv;
    int status;

    status = emmc_hci_bus_width_switch(emmc, bus_width);
    if (status) {
        printf("Host controller switch bus width failed!!!\n");
        return status;
    }

    status = emmc_device_bus_width_switch(emmc, bus_width);
    if (status) {
        printf("Device switch bus width failed!!!\n");
        return status;
    }

    return 0;
}


static int arasan_emmc_write(struct arasan_emmc_ctrl_t *emmc, uint32_t start_block_number, uint32_t blkcnt,
        const void *write_buf)
{
    int ret;
    uint32_t i = 0;
    uint32_t temp = 0;
    uint32_t blk_size_cnt = 0;
    uint32_t delay_loop_count = 0;
    uint32_t *src = (u32 *)write_buf;

    if (EMMC_CHECK_VALID(emmc) || write_buf == NULL) {
        printf("eMMC parameter address is invalid.\n");
        return -EINVAL;
    }

    if (start_block_number > (AX_EMMC_BLOCK_COUNT - 1)) {
        printf("The start block number or end block number is out of range\n");
        return -ERANGE;
    }
    if (blkcnt > AX_EMMC_BLOCK_REG_MAX) {
        printf("Total number of block count value is out of block count register range\n");
        return -ERANGE;
    }

    /* Issue CMD13 to Device sends its status register */
    ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_ARG1_RELATIVE_ADDR,
            (AX_EMMC_CMDTM_CMD13 |
             AX_EMMC_CMDTM_RESPONSE_R1));
    if (ret) {
        printf("eMMC CMD13 transfer failed Status: %d\n", ret);
        return ret;
    }

    /* Issue CMD16 to set Block length of 512 bytes */
    if (!((emmc->speed_mode = EMMC_MODE_HS400) ||
                (emmc->speed_mode = EMMC_MODE_DDR50))) {
        ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_BLOCK_SIZE,
                (AX_EMMC_CMDTM_CMD16 |
                 AX_EMMC_CMDTM_RESPONSE_R1));
        if (ret) {
            printf("eMMC CMD16 transfer failed Status: %d\n",
                    ret);
            return ret;
        }
    }

    blk_size_cnt = (AX_EMMC_BLOCK_SIZE | (blkcnt << 16));

    /* Issue CMD25 to write multiple blocks of data */
    ret = sd_issue_command(emmc, 0x0, blk_size_cnt, start_block_number,
            (AX_EMMC_CMDTM_CMD25 | AX_EMMC_CMDTM_RESPONSE_R1 |
             AX_EMMC_CMDTM_DATA_PRESENT | AX_EMMC_CMDTM_MULTI_BLOCK_EN |
             AX_EMMC_CMDTM_ACMD12_EN));
    if (ret) {
        printf("eMMC CMD25 transfer failed Status: %d\n", ret);
        return ret;
    }

    for (uint32_t block = 0; block <= blkcnt; block++) {
        delay_loop_count = DELAY_LOOP_COUNT;
        /* This loop will wait for Buffer Read Ready */
        do {
            temp = arasan_reg_read32(emmc->reg_base,
                    AX_EMMC_INTERRUPT);
            temp = temp & AX_EMMC_INTERRUPT_WR_BUF_READY;
            if (temp == 0x0) {
                mdelay(MILLISECOND_1);
            } else {
                break;
            }
        } while (--delay_loop_count > 0);
        if (delay_loop_count == 0) {
            printf("Timeout : Detect write buffer is not in ready state\n");
            return -ETIMEDOUT;
        }
        arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT, temp);
        /* Read  data from Buffer data port register */
        for (i = 0; i < (CONFIG_EMMC_BLOCK_SIZE / 4); i++) {
            arasan_reg_write32(emmc->reg_base, AX_EMMC_DATA,
                    src[((block * CONFIG_EMMC_BLOCK_SIZE) / 4) + i]);
        }
    }
    delay_loop_count = DELAY_LOOP_COUNT;
    do {
        temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_INTERRUPT);
        temp = temp & (AX_EMMC_INTERRUPT_ERROR |
                AX_EMMC_INTERRUPT_CMD_COMPLETE |
                AX_EMMC_INTERRUPT_TRFR_COMPLETE);
        if (temp == AX_EMMC_INTERRUPT_ERROR) {
            printf("eMMC interrupt error: %d\n",
                    AX_EMMC_INTERRUPT_ERROR);
            return -EACCES;
        }
        if (temp != AX_EMMC_INTERRUPT_TRFR_COMPLETE) {
            mdelay(MILLISECOND_1);
        } else {
            break;
        }
    } while (--delay_loop_count > 0);
    if (delay_loop_count == 0) {
        printf("Timeout : Transfer complete interrupt is not set\n");
        return -ETIMEDOUT;
    }
    arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT, temp);

    return 0;
}

static int arasan_emmc_read(struct arasan_emmc_ctrl_t *emmc, uint32_t start_block_number, uint32_t blkcnt,
        void *read_buf)
{
    int ret;
    uint32_t i = 0;
    uint32_t temp = 0;
    uint32_t blk_size_cnt = 0;
    uint32_t delay_loop_count = 0;
    uint32_t *dst = (u32 *)read_buf;

    if (EMMC_CHECK_VALID(emmc) || read_buf == NULL) {
        printf("eMMC parameter address is invalid.\n");
        return -EINVAL;
    }

    if (start_block_number > (AX_EMMC_BLOCK_COUNT - 1)) {
        printf("The start block number or  end block number is out of range\n");
        return -ERANGE;
    }
    if (blkcnt > AX_EMMC_BLOCK_REG_MAX) {
        printf("Total number of block count value is out of block count register range\n");
        return -ERANGE;
    }

    /* Issue CMD13 to Device sends its status register */
    ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_ARG1_RELATIVE_ADDR,
            (AX_EMMC_CMDTM_CMD13 |
             AX_EMMC_CMDTM_RESPONSE_R1));
    if (ret) {
        printf("eMMC CMD13 transfer failed Status: %d\n", ret);
        return ret;
    }

    /* Issue CMD16 to set Block length of 512 bytes */
    ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_BLOCK_SIZE,
            (AX_EMMC_CMDTM_CMD16 |
             AX_EMMC_CMDTM_RESPONSE_R1));
    if (ret) {
        printf("eMMC CMD16 transfer failed Status: %d\n", ret);
        return ret;
    }

    blk_size_cnt = AX_EMMC_BLOCK_SIZE | (blkcnt << 16);

    /* Issue CMD18 to read multiple blocks of data */
    ret = sd_issue_command(
            emmc, 0x0, blk_size_cnt, start_block_number,
            (AX_EMMC_CMDTM_CMD18 | AX_EMMC_CMDTM_RESPONSE_R1 |
             AX_EMMC_CMDTM_DATA_PRESENT | AX_EMMC_CMDTM_MULTI_BLOCK_EN |
             AX_EMMC_CMDTM_DATA_READ | AX_EMMC_CMDTM_ACMD12_EN));

    if (ret) {
        printf("eMMC CMD18 transfer failed Status: %d\n", ret);
        return ret;
    }
    for (uint32_t block = 0;
            block <= blkcnt; block++) {
        delay_loop_count = DELAY_LOOP_COUNT;
        /* This loop will wait for Buffer Read Ready */
        do {
            temp = arasan_reg_read32(emmc->reg_base,
                    AX_EMMC_INTERRUPT);
            temp = temp & AX_EMMC_INTERRUPT_RD_BUF_READY;
            if (temp == 0x0) {
                mdelay(MILLISECOND_1);
            } else {
                break;
            }
        } while (--delay_loop_count > 0);
        if (delay_loop_count == 0) {
            printf("Timeout : Detect read buffer is not in ready state\n");
            return -ETIMEDOUT;
        }
        arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT, temp);
        /* Read data from Buffer data port register */
        for (i = 0; i < (CONFIG_EMMC_BLOCK_SIZE / 4); i++) {
            dst[((block * CONFIG_EMMC_BLOCK_SIZE) / 4) + i] =
                arasan_reg_read32(emmc->reg_base, AX_EMMC_DATA);
        }
    }
    delay_loop_count = DELAY_LOOP_COUNT;
    do {
        temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_INTERRUPT);
        temp = temp & (AX_EMMC_INTERRUPT_ERROR |
                AX_EMMC_INTERRUPT_CMD_COMPLETE |
                AX_EMMC_INTERRUPT_TRFR_COMPLETE);
        if (temp == AX_EMMC_INTERRUPT_ERROR) {
            printf("eMMC interrupt error: %d\n",
                    AX_EMMC_INTERRUPT_ERROR);
            return -EACCES;
        }
        if (temp != AX_EMMC_INTERRUPT_TRFR_COMPLETE) {
            mdelay(MILLISECOND_1);
        } else {
            break;
        }
    } while (--delay_loop_count > 0);
    if (delay_loop_count == 0) {
        printf("Timeout : Transfer complete interrupt is not set\n");
        return -ETIMEDOUT;
    }
    arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT, temp);

    return 0;
}


static int arasan_emmc_dma_write(struct arasan_emmc_ctrl_t *emmc, uint32_t start_block_number, uint32_t blkcnt,
        const void *write_buf, uint32_t dma_param)
{
    uint32_t temp = 0;
    uint32_t blk_size_cnt = 0;
    uint32_t delay_loop_count = 0;
    uint32_t dma_mode;
    uint32_t dma_addr = 0;
    int ret;

    if (EMMC_CHECK_VALID(emmc) || write_buf == NULL) {
        printf("eMMC parameter address is invalid.\n");
        return -EINVAL;
    }

    if (start_block_number > (AX_EMMC_BLOCK_COUNT - 1)) {
        printf(
                "The start block number or end block number is out of range\n");
        return -ERANGE;
    }
    if (blkcnt > AX_EMMC_BLOCK_REG_MAX) {
        printf(
                "Total number of block count value is out of block count register range\n");
        return -ERANGE;
    }

    /* Issue CMD13 to Device sends its status register */
    ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_ARG1_RELATIVE_ADDR,
            (AX_EMMC_CMDTM_CMD13 |
             AX_EMMC_CMDTM_RESPONSE_R1));
    if (ret) {
        printf("eMMC CMD13 transfer failed Status: %d\n", ret);
        return ret;
    }

    /* Issue CMD16 to set Block length of 512 bytes */
    if (!((emmc->speed_mode == EMMC_MODE_HS400) ||
                (emmc->speed_mode == EMMC_MODE_DDR50))) {
        ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_BLOCK_SIZE,
                (AX_EMMC_CMDTM_CMD16 |
                 AX_EMMC_CMDTM_RESPONSE_R1));
        if (ret) {
            printf("eMMC CMD16 transfer failed Status: %d\n",
                    ret);
            return ret;
        }
    }

    blk_size_cnt = (AX_EMMC_BLOCK_SIZE | (blkcnt << 16));

    /* Configure DMA */
    dma_mode = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL0);
    dma_mode &= (0x3 << 3);
    if (dma_mode == AX_EMMC_CONTROL0_DMA_SDMA) {
        /* printf("SDMA mode\n"); */
        blk_size_cnt |= dma_param;
        dma_addr = (uintptr_t)write_buf;
    } else if (dma_mode == AX_EMMC_CONTROL0_DMA_ADMA2_32BIT) {
        /* printf("ADMA mode\n"); */
        arasan_reg_write32(emmc->reg_base, AX_EMMC_ADMA_SYS_ADDR_LOW,
                dma_param);
        arasan_reg_write32(emmc->reg_base, AX_EMMC_ADMA_SYS_ADDR_HIGH,
                0x0);
    } else {
        printf("INCORRECT DMA MODE SELECTED, REG (0x28):  %d\n",
                arasan_reg_read32(emmc->reg_base,
                    AX_EMMC_CONTROL0));
        return -EINVAL;
    }

    /* Make sure the controller sees the data the CPU wrote */
    emmc_dma_flush(write_buf, blkcnt * AX_EMMC_BLOCK_SIZE);

    /* Issue CMD25 to write multiple blocks of data */
    ret = sd_issue_command(emmc, dma_addr, blk_size_cnt, start_block_number,
            (AX_EMMC_CMDTM_CMD25 | AX_EMMC_CMDTM_RESPONSE_R1 |
             AX_EMMC_CMDTM_DATA_PRESENT | AX_EMMC_CMDTM_MULTI_BLOCK_EN |
             AX_EMMC_CMDTM_ACMD12_EN | AX_EMMC_CMDTM_DMA_EN));
    if (ret) {
        printf("eMMC CMD25 transfer failed Status: %d\n", ret);
        return ret;
    }

    delay_loop_count = DELAY_LOOP_COUNT;
    do {
        temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_INTERRUPT);
        // Handle DMA boundary interrupt
        if ((dma_mode == AX_EMMC_CONTROL0_DMA_SDMA) &&
                (temp & AX_EMMC_INTERRUPT_DMA)) {
            uint32_t next_dma_addr = 0;
            // Read updated SDMA address (next position)
            next_dma_addr = arasan_reg_read32(
                    emmc->reg_base,
                    AX_EMMC_ARG2); // Read current SDMA System Address Register

            // Resume SDMA by writing the MSB of address
            arasan_reg_write32(
                    emmc->reg_base, AX_EMMC_ARG2,
                    next_dma_addr); // Assign again current SDMA System Address Register

            // Clear DMA interrupt bit (W1C)
            arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT,
                    AX_EMMC_INTERRUPT_DMA);
        }

        // Transfer complete
        if (temp & AX_EMMC_INTERRUPT_TRFR_COMPLETE) {
            // Clear interrupt
            arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT,
                    AX_EMMC_INTERRUPT_TRFR_COMPLETE);
            return 0;
        }

        // Any error?
        if (temp & AX_EMMC_INTERRUPT_ERROR) {
            printf("SDMA/ADMA interrupt error reg 0x30:  %d\r\n", temp);
            arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT,
                    temp & AX_EMMC_INTERRUPT_ERROR);
            return -EACCES;
        }

        mdelay(1);

    } while (--delay_loop_count > 0);

    printf("Timeout waiting for SDMA/ADMA transfer complete\r\n");
    return -ETIMEDOUT;
}

static int arasan_emmc_dma_read(struct arasan_emmc_ctrl_t *emmc, uint32_t start_block_number, uint32_t blkcnt,
        void *read_buf, uint32_t dma_param)
{
    uint32_t temp = 0;
    uint32_t blk_size_cnt = 0;
    uint32_t delay_loop_count = 0;
    uint32_t dma_mode;
    uint32_t dma_addr = 0;
    uint32_t next_dma_addr = 0;
    int ret;

    if (EMMC_CHECK_VALID(emmc) || read_buf == NULL) {
        printf("eMMC parameter address is invalid.\n");
        return -EINVAL;
    }

    if (start_block_number > (AX_EMMC_BLOCK_COUNT - 1)) {
        printf("The start block number or  end block number is out of range\n");
        return -ERANGE;
    }
    if (blkcnt > AX_EMMC_BLOCK_REG_MAX) {
        printf("Total number of block count value is out of block count register range\n");
        return -ERANGE;
    }

    /* Issue CMD13 to Device sends its status register */
    ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_ARG1_RELATIVE_ADDR,
            (AX_EMMC_CMDTM_CMD13 |
             AX_EMMC_CMDTM_RESPONSE_R1));
    if (ret) {
        printf("eMMC CMD13 transfer failed Status: %d\n", ret);
        return ret;
    }

    /* Issue CMD16 to set Block length of 512 bytes */
    ret = sd_issue_command(emmc, 0x0, 0x0, AX_EMMC_BLOCK_SIZE,
            (AX_EMMC_CMDTM_CMD16 |
             AX_EMMC_CMDTM_RESPONSE_R1));
    if (ret) {
        printf("eMMC CMD16 transfer failed Status: %d\n", ret);
        return ret;
    }

    blk_size_cnt = AX_EMMC_BLOCK_SIZE | (blkcnt << 16);

    /* Configure DMA */
    dma_mode = arasan_reg_read32(emmc->reg_base, AX_EMMC_CONTROL0);
    dma_mode &= (0x3 << 3);
    if (dma_mode == AX_EMMC_CONTROL0_DMA_SDMA) {
        blk_size_cnt |= dma_param;
        dma_addr = (uint32_t)(uintptr_t)read_buf;
    } else if (dma_mode == AX_EMMC_CONTROL0_DMA_ADMA2_32BIT) {
        arasan_reg_write32(emmc->reg_base, AX_EMMC_ADMA_SYS_ADDR_LOW,
                dma_param);
        arasan_reg_write32(emmc->reg_base, AX_EMMC_ADMA_SYS_ADDR_HIGH,
                0x0);
    } else {
        printf("INCORRECT DMA MODE SELECTED, REG (0x28):  %d\n",
                arasan_reg_read32(emmc->reg_base,
                    AX_EMMC_CONTROL0));
        return -EINVAL;
    }

    /*
     * Invalidate before DMA so no dirty line can be evicted on top of the
     * incoming data while the transfer is running.
     */
    emmc_dma_invalidate(read_buf, blkcnt * AX_EMMC_BLOCK_SIZE);

    /* Issue CMD18 to read multiple blocks of data */
    ret = sd_issue_command(
            emmc, dma_addr, blk_size_cnt, start_block_number,
            (AX_EMMC_CMDTM_CMD18 | AX_EMMC_CMDTM_RESPONSE_R1 |
             AX_EMMC_CMDTM_DATA_PRESENT | AX_EMMC_CMDTM_MULTI_BLOCK_EN |
             AX_EMMC_CMDTM_DATA_READ | AX_EMMC_CMDTM_ACMD12_EN |
             AX_EMMC_CMDTM_DMA_EN));
    if (ret) {
        printf("eMMC CMD18 transfer failed Status: %d\n", ret);
        return ret;
    }

    delay_loop_count = DELAY_LOOP_COUNT;
    do {
        temp = arasan_reg_read32(emmc->reg_base, AX_EMMC_INTERRUPT);
        // Handle DMA boundary interrupt
        if ((dma_mode == AX_EMMC_CONTROL0_DMA_SDMA) &&
                (temp & AX_EMMC_INTERRUPT_DMA)) {
            // Read updated SDMA address (next position)
            next_dma_addr = arasan_reg_read32(emmc->reg_base, AX_EMMC_ARG2); // Read current SDMA System Address Register

            // Resume SDMA by writing the MSB of address
            arasan_reg_write32(emmc->reg_base, AX_EMMC_ARG2, next_dma_addr); // Assign again current SDMA System Address Register

            // Clear DMA interrupt bit (W1C)
            arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT,
                    AX_EMMC_INTERRUPT_DMA);
        }

        // Transfer complete
        if (temp & AX_EMMC_INTERRUPT_TRFR_COMPLETE) {
            arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT,
                    AX_EMMC_INTERRUPT_TRFR_COMPLETE);
            /* Drop lines speculatively fetched during DMA */
            emmc_dma_invalidate(read_buf, blkcnt * AX_EMMC_BLOCK_SIZE);
            // printf("SDMA/ADMA Read Transfer Complete\r\n\n");
            return 0;
        }

        // Any error?
        if (temp & AX_EMMC_INTERRUPT_ERROR) {
            printf("SDMA/ADMA interrupt error reg 0x30:  %d\r\n", temp);
            arasan_reg_write32(emmc->reg_base, AX_EMMC_INTERRUPT,
                    temp & AX_EMMC_INTERRUPT_ERROR);
            return -EACCES;
        }

        mdelay(1);

    } while (--delay_loop_count > 0);

    printf("Timeout waiting for SDMA/ADMA transfer complete\r\n");
    return -ETIMEDOUT;
}

static int arasan_emmc_write_data(struct ax_emmc_ctrl *c, uint32_t start, uint32_t blkcnt, const void *src)
{
    struct arasan_emmc_ctrl_t *emmc = c->priv;

    if (emmc->trans_mode == EMMC_PIO) {
        return arasan_emmc_write(emmc, start, blkcnt, src);
    } else if (emmc->trans_mode == EMMC_SDMA) {
        return arasan_emmc_dma_write(emmc, start, blkcnt, src, AX_EMMC_BLKSIZECNT_SDMA_8KB);
    } else if (emmc->trans_mode == EMMC_ADMA) {
        u32 total_size;
        u32 current = 0;
        struct desp_t *table = &adma_table;
        int i;

        memset(table, 0, sizeof(*table));
        total_size = blkcnt * AX_EMMC_BLOCK_SIZE;
        for (i = 0; i < EMMC_ADMA_MAX_TABLE; i++) {
            table->line[i].addr = (uint32_t)(uintptr_t)(src + current);
            table->line[i].length = (total_size > AX_EMMC_1BLOCK) ? 0 : total_size;
            table->line[i].attr = ADMA_VALID | ADMA_ACT_TRAN;
            if(total_size > AX_EMMC_1BLOCK) {
                total_size -= AX_EMMC_1BLOCK;
                current += AX_EMMC_1BLOCK;
            } else {
                table->line[i].attr |= ADMA_END;
                break;
            }
        }
        /* Controller fetches the descriptors from DRAM */
        emmc_dma_flush(table, sizeof(*table));

        return arasan_emmc_dma_write(emmc, start, blkcnt, src, (uint32_t)(uintptr_t)table);
    } else {
        return -EINVAL;
    }
}

static int arasan_emmc_read_data(struct ax_emmc_ctrl *c, uint32_t start, uint32_t blkcnt, void *dst)
{
    struct arasan_emmc_ctrl_t *emmc = c->priv;

    if (emmc->trans_mode == EMMC_PIO) {
        return arasan_emmc_read(emmc, start, blkcnt, dst);
    } else if (emmc->trans_mode == EMMC_SDMA) {
        return arasan_emmc_dma_read(emmc, start, blkcnt, dst, AX_EMMC_BLKSIZECNT_SDMA_8KB);
    } else if (emmc->trans_mode == EMMC_ADMA) {
        u32 total_size;
        u32 current = 0;
        struct desp_t *table = &adma_table;
        int i;

        memset(table, 0, sizeof(*table));
        total_size = blkcnt * AX_EMMC_BLOCK_SIZE;
        for (i = 0; i < EMMC_ADMA_MAX_TABLE; i++) {
            table->line[i].addr = (uint32_t)(uintptr_t)(dst + current);
            table->line[i].length = (total_size > AX_EMMC_1BLOCK) ? 0 : total_size;
            table->line[i].attr = ADMA_VALID | ADMA_ACT_TRAN;
            if(total_size > AX_EMMC_1BLOCK) {
                total_size -= AX_EMMC_1BLOCK;
                current += AX_EMMC_1BLOCK;
            } else {
                table->line[i].attr |= ADMA_END;
                break;
            }
        }
        /* Controller fetches the descriptors from DRAM */
        emmc_dma_flush(table, sizeof(*table));

        return arasan_emmc_dma_read(emmc, start, blkcnt, dst, (uint32_t)(uintptr_t)table);
    } else {
        return -EINVAL;
    }
}

/* Send one R1 command of the erase sequence and check the device status */
static int arasan_emmc_erase_cmd(struct arasan_emmc_ctrl_t *emmc, uint32_t cmd,
        uint32_t arg)
{
    uint32_t r1;
    int ret;

    ret = sd_issue_command(emmc, 0, 0, arg, cmd);
    if (ret)
        return ret;

    r1 = arasan_reg_read32(emmc->reg_base, AX_EMMC_RESP0);
    if (r1 & EMMC_R1_ERASE_ERRORS) {
        printf("eMMC erase error, device status 0x%08x\n", r1);
        return -EIO;
    }

    return 0;
}

/*
 * Erase exactly [start, start + blkcnt) with TRIM. A plain erase (CMD38 with
 * argument 0) works on whole erase groups, so it would also wipe the blocks
 * around the range.
 */
static int arasan_emmc_erase(struct ax_emmc_ctrl *c, uint32_t start, uint32_t blkcnt)
{
    struct arasan_emmc_ctrl_t *emmc = c->priv;
    uint8_t sec_feature;
    int ret;

    if (EMMC_CHECK_VALID(emmc)) {
        printf("eMMC parameter address is invalid.\n");
        return -EINVAL;
    }

    if (!blkcnt || start >= AX_EMMC_BLOCK_COUNT ||
        blkcnt > AX_EMMC_BLOCK_COUNT - start) {
        printf("The erase range is outside the device\n");
        return -ERANGE;
    }

    /* A device without TRIM could erase whole erase groups instead */
    ret = emmc_read_ext_csd_reg(emmc, EXT_CSD_SEC_FEATURE, &sec_feature);
    if (ret)
        return ret;
    if (!(sec_feature & EXT_CSD_SEC_FEATURE_TRIM_EN)) {
        printf("eMMC does not support TRIM, nothing erased\n");
        return -EOPNOTSUPP;
    }

    ret = arasan_emmc_erase_cmd(emmc, AX_EMMC_CMDTM_CMD35 | AX_EMMC_CMDTM_RESPONSE_R1,
            start);
    if (!ret)
        ret = arasan_emmc_erase_cmd(emmc, AX_EMMC_CMDTM_CMD36 | AX_EMMC_CMDTM_RESPONSE_R1,
                start + blkcnt - 1);
    /*
     * R1 instead of R1b: the controller would time the busy phase itself, and
     * its limit is too short for a large range. Poll the device status instead.
     */
    if (!ret)
        ret = arasan_emmc_erase_cmd(emmc, AX_EMMC_CMDTM_CMD38 | AX_EMMC_CMDTM_RESPONSE_R1,
                MMC_TRIM_ARG);
    if (ret)
        return ret;

    if (read_poll_timeout(arasan_emmc_erase_cmd, ret,
            ret || EMMC_R1_STATE(arasan_reg_read32(emmc->reg_base, AX_EMMC_RESP0)) ==
                   EMMC_R1_STATE_TRAN,
            1000, EMMC_TRIM_TIMEOUT_MS * 1000,
            emmc, AX_EMMC_CMDTM_CMD13 | AX_EMMC_CMDTM_RESPONSE_R1,
            AX_EMMC_ARG1_RELATIVE_ADDR)) {
        printf("eMMC TRIM timeout, device status 0x%08x\n",
                arasan_reg_read32(emmc->reg_base, AX_EMMC_RESP0));
        return -ETIMEDOUT;
    }

    return ret;
}

static uint32_t arasan_emmc_get_block_size(struct ax_emmc_ctrl *c)
{
    return AX_EMMC_BLOCK_SIZE;
}

static uint32_t arasan_emmc_get_block_count(struct ax_emmc_ctrl *c)
{
    return AX_EMMC_BLOCK_COUNT;
}

static const struct ax_emmc_ops arasan_emmc_ops = {
    .probe = arasan_emmc_probe,
    .init = arasan_emmc_init,
    .reset = arasan_emmc_reset,
    .set_transfer= arasan_emmc_set_transfer,
    .set_speed = arasan_emmc_set_speed,
    .set_bus_width = arasan_emmc_set_bus_width,
    .read = arasan_emmc_read_data,
    .write = arasan_emmc_write_data,
    .erase = arasan_emmc_erase,
    .get_block_size = arasan_emmc_get_block_size,
    .get_block_count = arasan_emmc_get_block_count,
};

const struct ax_emmc_driver arasan_emmc_driver = {
    .name = "arasan-sdhci",
    .ops = &arasan_emmc_ops,
    .priv_size = sizeof(struct arasan_emmc_ctrl_t),
};

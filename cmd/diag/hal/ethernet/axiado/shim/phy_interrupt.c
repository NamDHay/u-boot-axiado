/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>
#include <asm/io.h>
#include <asm/unaligned.h>
#include <linux/delay.h>
#include <linux/iopoll.h>
#include <linux/bitmap.h>
#include <irq_func.h>

#include "ax_mdio.h"
#include "axiado_hcp.h"
#include "shim_platform.h"
#include "mac_config.h"
#include "phy_interrupt.h"
#include "shim_common.h"

static bool shim_mac_idx_valid(int mac_idx)
{
	return mac_idx >= 0 && mac_idx < MAX_MAC_CNT;
}

/**
 * hfifo_irq_set_csr_val - Common function to enable/disable HFIFO interrupts
 * @mac_idx: MAC index
 * @enable: true to enable, false to disable
 */
static void hfifo_irq_set_csr_val(int mac_idx, bool enable)
{
	u32 csr_addr;
	u32 val;

	if (!shim_mac_idx_valid(mac_idx))
		return;

	csr_addr = SHIM_MAC_IRQ_CSR + (mac_idx * SHIM_MAC_REG_ADDR_SIZE);
	val = shim_read_word(csr_addr);

	if (enable)
		val |= (CSR_REG_BIT_HPI_IRQ_EN | CSR_REG_BIT_MAC_IRQ_EN);
	else
		val &= ~(CSR_REG_BIT_HPI_IRQ_EN | CSR_REG_BIT_MAC_IRQ_EN);

	val &= ~(CSR_REG_BIT_MAC_MON | CSR_REG_BIT_MACPHY_MON |
		 CSR_REG_BIT_RX_FIFO_MON);

	shim_write_word(csr_addr, val);
}

/**
 * shim_irq_set_csr_val - Common function to enable/disable MAC interrupts
 * @mac_idx: MAC index
 * @enable: true to enable, false to disable
 */
static void shim_irq_set_csr_val(int mac_idx, bool enable)
{
	u32 csr_addr;
	u32 val;

	if (!shim_mac_idx_valid(mac_idx))
		return;

	csr_addr = SHIM_MAC_IRQ_CSR + (mac_idx * SHIM_MAC_REG_ADDR_SIZE);
	val = shim_read_word(csr_addr);

	if (enable)
		val |= (CSR_REG_BIT_MACPHY_IRQ_EN | CSR_REG_BIT_MAC_IRQ_EN);
	else
		val &= ~(CSR_REG_BIT_MACPHY_IRQ_EN | CSR_REG_BIT_MAC_IRQ_EN);

	shim_write_word(csr_addr, val);
}

/**
 * shim_irq_enable - Enables IRQ for the given mac
 * @mac_idx: MAC index
 *
 * This function enables the interrupt in the hardware CSR.
 * It also clears any stale W1C (Write-1-to-Clear) status bits
 * in the Monitor and CSR registers before enabling to prevent
 * spurious interrupts immediately upon enable.
 */
void shim_irq_enable(int mac_idx)
{
	u32 mon_addr, csr_addr, val;

	if (!shim_mac_idx_valid(mac_idx)) {
		// printf("shim_irq_enable: invalid mac_idx %d\n", mac_idx);
		return;
	}

	mon_addr = SHIM_MAC_MON + (mac_idx * SHIM_MAC_REG_ADDR_SIZE);
	csr_addr = SHIM_MAC_IRQ_CSR + (mac_idx * SHIM_MAC_REG_ADDR_SIZE);

	/* 1: Clear W1C status bits in the Monitor Register (SHIM_MAC_MON).
	 * Writing '1' clears the flag. Only write the bits we want to clear.
	 */
	shim_write_word(mon_addr, MON_REG_BIT_AUTO_NEG_MON |
				  MON_REG_BIT_SYNC_STATUS_MON);

	/* 2: Clear W1C status bits in the CSR Register AND enable interrupts.
	 */
	val = shim_read_word(csr_addr);

	/* Clear status bits (W1C) */
	val |= (CSR_REG_BIT_MACPHY_MON | CSR_REG_BIT_MAC_MON);

	/* Set enable bits */
	val |= (CSR_REG_BIT_MACPHY_IRQ_EN | CSR_REG_BIT_MAC_IRQ_EN);

	shim_write_word(csr_addr, val);

	// printf("MAC-%d IRQ enabled and status cleared\n", mac_idx);
}

/**
 * shim_irq_disable - Disables IRQ for the given mac
 * @mac_idx: MAC index
 */
void shim_irq_disable(int mac_idx)
{
	if (!shim_mac_idx_valid(mac_idx)) {
		// printf("shim_irq_disable: invalid mac_idx %d\n", mac_idx);
		return;
	}

	shim_irq_set_csr_val(mac_idx, false);
	// printf("MAC-%d IRQ disabled\n", mac_idx);
}

/**
 * hfifo_irq_enable - Enables HFIFO IRQ for the given mac
 * @mac_idx: MAC index
 *
 */
void hfifo_irq_enable(int mac_idx)
{
	u32 mon_addr, csr_addr, val;

	if (!shim_mac_idx_valid(mac_idx)) {
		// printf("shim_irq_disable: invalid mac_idx %d\n", mac_idx);
		return;
	}

	mon_addr = RX_PACKET_FIFO_0;
	csr_addr = SHIM_MAC_IRQ_CSR + (mac_idx * SHIM_MAC_REG_ADDR_SIZE);

	val = shim_read_word(mon_addr);
	val |= BIT(RX_FIFO_OVF_IRQ_EN) | BIT(RX_FIFO_DAV_IRQ_EN);
	val |= BIT(RX_FIFO_OVF_MON) | BIT(RX_FIFO_DAV_MON);
	val &= ~BIT(RX_FIFO_RST);
	shim_write_word(mon_addr, val);

	val = shim_read_word(csr_addr);
	val &= ~CSR_REG_BIT_MACPHY_IRQ_EN;
	val |= CSR_REG_BIT_MAC_IRQ_EN | CSR_REG_BIT_HPI_IRQ_EN;
	val |= CSR_REG_BIT_MAC_MON | CSR_REG_BIT_MACPHY_MON |
	       CSR_REG_BIT_RX_FIFO_MON;
	shim_write_word(csr_addr, val);

	// printf("MAC-%d HFIFO IRQ enabled\n", mac_idx);
}

/**
 * hfifo_irq_disable - Disables HFIFO IRQ for the given mac
 * @mac_idx: MAC index
 */
void hfifo_irq_disable(int mac_idx)
{
	if (!shim_mac_idx_valid(mac_idx)) {
		// printf("shim_irq_disable: invalid mac_idx %d\n", mac_idx);
		return;
	}

	hfifo_irq_set_csr_val(mac_idx, false);
	// printf("MAC-%d HFIFO IRQ disabled\n", mac_idx);
}

/**
 * shim_mac_disable_all_irq - Disables all registered mac's IRQs
 *
 * This is typically called during driver unload or suspend.
 * It uses synchronize_irq() to ensure no handlers are running.
 */
void shim_mac_disable_all_irq(void)
{
	struct mac_phy *mac_cfg;
	int i;

	mac_cfg = hcp->mac_cfg;

	for (i = 0; i < MAX_MAC_CNT; i++) {
		/* Only disable if an IRQ was actually assigned */
		if (mac_cfg[i].irq > 0) {
			shim_irq_set_csr_val(i, false);
			// printf("MAC-%d IRQ disabled and synchronized\n", i);
		}
	}
}

/**
 * shim_mac_enable_all_irq - Enables all mac's IRQs, where appropriate.
 */
void shim_mac_enable_all_irq(void)
{
	struct mac_phy *mac_cfg;
	int i;

	mac_cfg = hcp->mac_cfg;

	for (i = 0; i < MAX_MAC_CNT; i++) {
		if (mac_cfg[i].irq > 0) {
			shim_irq_set_csr_val(i, true);
			// printf("MAC-%d IRQ enabled\n", i);
		}
	}
}

/**
 * shim_irq_ack - Acknowledges interrupt & check for interested bits.
 * @mac_id: MAC index
 *
 * Return: 1 if spurious (no interested bits set), 0 otherwise.
 */
static int shim_irq_ack(int mac_id)
{
	u32 val, csr_addr, mon_addr;

	if (!shim_mac_idx_valid(mac_id))
		return 1;

	csr_addr = SHIM_MAC_IRQ_CSR + (mac_id * SHIM_MAC_REG_ADDR_SIZE);
	mon_addr = SHIM_MAC_MON + (mac_id * SHIM_MAC_REG_ADDR_SIZE);

	/* Read monitor reg to check status */
	val = shim_read_word(mon_addr);

	if ((val & MON_REG_BIT_SYNC_STATUS_MON) ||
	    (val & MON_REG_BIT_AUTO_NEG_MON)) {
		/* Clear W1C bits in Monitor Reg */
		shim_write_word(mon_addr, MON_REG_BIT_AUTO_NEG_MON |
					  MON_REG_BIT_SYNC_STATUS_MON);

		/* Clear W1C bits in CSR reg */
		shim_write_word(csr_addr, CSR_REG_BIT_MACPHY_MON |
					  CSR_REG_BIT_MAC_MON);
	} else {
		/* Spurious or unrelated interrupt */
		return 1;
	}

	return 0;
}

static volatile bool hfifo_rx_ready[MAX_MAC_CNT];

bool hfifo_rx_ready_take(int mac_id)
{
	bool ready;

	if (!shim_mac_idx_valid(mac_id))
		return false;

	ready = hfifo_rx_ready[mac_id];
	hfifo_rx_ready[mac_id] = false;
	return ready;
}

static int hfifo_irq_ack(int mac_id)
{
	const u32 csr_mon_mask = CSR_REG_BIT_MAC_MON | CSR_REG_BIT_MACPHY_MON |
				 CSR_REG_BIT_RX_FIFO_MON;
	u32 csr_val, mon_val, csr_addr, mon_addr;
	bool ours = false;

	if (!shim_mac_idx_valid(mac_id))
		return 1;

	csr_addr = SHIM_MAC_IRQ_CSR + (mac_id * SHIM_MAC_REG_ADDR_SIZE);
	mon_addr = RX_PACKET_FIFO_0;

	mon_val = shim_read_word(mon_addr);
	csr_val = shim_read_word(csr_addr);

	ours = !!(mon_val & (BIT(RX_FIFO_OVF_MON) | BIT(RX_FIFO_DAV_MON)) ||
		  (csr_val & CSR_REG_BIT_RX_FIFO_MON));

	if (mon_val & (BIT(RX_FIFO_OVF_MON) | BIT(RX_FIFO_DAV_MON))) {
		mon_val |= BIT(RX_FIFO_OVF_MON) | BIT(RX_FIFO_DAV_MON);
		mon_val &= ~BIT(RX_FIFO_RST);
		shim_write_word(mon_addr, mon_val);
	}

	csr_val |= csr_mon_mask;
	shim_write_word(csr_addr, csr_val);

	shim_write_word(HPI_CSR, 0x1);

	return ours ? 0 : 1;
}

/**
 * shim_phy_interrupt_handler - IRQ handler for given phy
 * @irq: IRQ number
 * @data: Pointer to mac_phy structure
 *
 * Handle the interrupt by acknowledging the SHIM wrapper and notifying phylib.
 *
 * Return: IRQ_HANDLED or IRQ_NONE
 */
void shim_phy_interrupt_handler(void *data)
{
	struct mac_phy *mac_cfg = (struct mac_phy *)data;
	int mac_id = mac_cfg->id;

    // printf("%s MAC-%d\n", __func__, mac_id);
	/* Ack the interrupt in the SHIM hardware */
	if (shim_irq_ack(mac_id))
		return; /* Spurious, but we handled the ACK attempt */

    shim_irq_disable(mac_id);
    shim_irq_enable(mac_id);
}

/**
 * hfifo_phy_interrupt_handler - IRQ handler for given HFIFO MAC
 * @irq: IRQ number
 * @data: Pointer to mac_phy structure
 *
 * Return: IRQ_HANDLED or IRQ_NONE
 */
void hfifo_phy_interrupt_handler(void *data)
{
	struct mac_phy *mac_cfg = (struct mac_phy *)data;
	int mac_id = mac_cfg->id;

    // printf("%s MAC-%d\n", __func__, mac_id);
	if (hfifo_irq_ack(mac_id))
		return;

	hfifo_rx_ready[mac_id] = true;
	/*
	 * Leave the IRQ off: an immediate re-enable re-fires while the frame is
	 * still in the FIFO. axiado_hcp_wait_rx() re-arms it once the app has
	 * drained the RX FIFO.
	 */
	hfifo_irq_disable(mac_id);
}

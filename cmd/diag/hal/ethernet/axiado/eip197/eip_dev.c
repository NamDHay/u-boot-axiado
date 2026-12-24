/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

/*
 * EIP-197 device: init sequence, option check, DMA memory and statistics.
 * The register work is in eip_hw.c / eip_fw.c, the packet path in eip_ring.c.
 */
#include <cpu_func.h>
#include <malloc.h>
#include <stdio.h>
#include <asm/io.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/iopoll.h>
#include <time.h>

#include "eip_priv.h"
#include "eip_api.h"

struct eip_dev eip;

const char eip_stat_names[EIP_STAT_COUNT][32] = {
    "eip_tx_pkts", "eip_tx_bytes", "eip_tx_drop",
    "eip_rx_pkts", "eip_rx_bytes", "eip_rx_err",
};

void eip_dma_flush(const void *p, size_t len)
{
    flush_dcache_range((ulong)p, (ulong)p + len);
}

void eip_dma_inval(const void *p, size_t len)
{
    invalidate_dcache_range((ulong)p, (ulong)p + len);
}

/* The engine must have at least the PEs and rings eip_cfg was written for. */
static int eip_check_options(void)
{
    u32 hia = eip_read_word(HIA_OPTIONS), hia2 = eip_read_word(HIA_OPTIONS2);
    u32 n_pes = (hia >> 4) & 0xf, n_rings = hia & 0xf;
    u32 n_la = hia2 & 0xf, n_inline = (hia2 >> 4) & 0xf;

    /* the ring arbiter numbers the interfaces after the rings: rings, LA, inline */
    eip.ifc_mask = ((1u << (n_rings + n_la + n_inline)) - 1) & ~((1u << n_rings) - 1);
    if (n_pes < eip_cfg.min_pes || n_rings < eip_cfg.min_rings) {
        printf("EIP: HIA_OPTIONS 0x%08x: %u PEs / %u rings, need %u / %u; %u LA + %u inline interfaces\n",
                hia, n_pes, n_rings, eip_cfg.min_pes, eip_cfg.min_rings, n_la, n_inline);
        return -ENODEV;
    }
    return 0;
}

static int eip_dma_alloc(void)
{
    if (eip.dma)
        return 0;

    eip.dma = memalign(__alignof__(struct eip_dma), sizeof(*eip.dma));
    if (!eip.dma)
        return -ENOMEM;
    /* the ring and token registers hold 32-bit addresses */
    if (upper_32_bits((ulong)eip.dma + sizeof(*eip.dma))) {
        free(eip.dma);
        eip.dma = NULL;
        return -ERANGE;
    }
    return 0;
}

int eip_init(void)
{
    int ret;

    if (eip.ready)
        return 0;

    ret = eip_check_options();
    if (ret)
        return ret;
    ret = eip_dma_alloc();
    if (ret)
        return ret;
    memset(eip.dma, 0, sizeof(*eip.dma));
    memset(&eip.st, 0, sizeof(eip.st));

    eip_hw_config();
    ret = eip_fw_start();
    if (ret)
        return ret;
    eip_class_config();
    eip_ring_config();
#ifdef CONFIG_AXIADO_HCP_EIP_IRQ
    eip_irq_init();
#endif

    eip.ready = true;
    printf("EIP-197 packet path ready (%d PEs, %d rings x %d slots)\n", EIP_NPE, EIP_NRING, EIP_RING_SLOTS);
    return 0;
}

int eip_send(u8 mac_idx, const void *frame, u32 len)
{
    if (!eip.ready)
        return -ENODEV;
    return eip_ring_send(mac_idx, frame, len);
}

int eip_recv(void *buf, u32 max_len)
{
    if (!eip.ready)
        return -ENODEV;
    return eip_ring_recv(buf, max_len);
}

int eip_wait_rx(uint timeout_ms)
{
    ulong t0 = get_timer(0);

    if (!eip.ready)
        return -ENODEV;
#ifdef CONFIG_AXIADO_HCP_EIP_IRQ
    /*
     * The IRQ handler leaves the source masked; the caller has drained the
     * ring, so re-arm it. The source is a level, so a frame that already
     * arrived raises the IRQ at once; the pending check covers the rest.
     */
    eip.rx_ready = false;
    eip_irq_arm();
    if (eip_ring_rx_pending())
        return 1;
    while (!eip.rx_ready) {
        if (get_timer(t0) >= timeout_ms) {
            eip.wait_timeout++;
            return eip_ring_rx_pending();	/* lost IRQ costs only the wait */
        }
        udelay(EIP_POLL_US);
    }
    eip.wait_irq++;
    return 1;
#else
    while (!eip_ring_rx_pending()) {
        if (get_timer(t0) >= timeout_ms)
            return 0;
        udelay(EIP_POLL_US);
    }
    return 1;
#endif
}

void eip_rx_dump_set(bool on)
{
    eip.rx_dump = on;
}

void eip_get_stats(u64 data[EIP_STAT_COUNT])
{
    data[0] = eip.st.tx_pkts;
    data[1] = eip.st.tx_bytes;
    data[2] = eip.st.tx_drop;
    data[3] = eip.st.rx_pkts;
    data[4] = eip.st.rx_bytes;
    data[5] = eip.st.rx_err;
}


/* Where did the frame stop? Compare the ring counters with the engine state. */
void eip_print_status(void)
{
    u32 w = eip_read_word(HIA_RDR_0_PROC_COUNT);

    printf("EIP ready %d, tx_head %u, rx_head[0] %u\n", eip.ready, eip.tx_head, eip.rx_head[0]);
    printf("CDR0 COUNT 0x%08x PROC_COUNT 0x%08x PROC_PNTR 0x%x STAT 0x%x\n",
            eip_read_word(HIA_CDR_0_COUNT), eip_read_word(HIA_CDR_0_PROC_COUNT),
            eip_read_word(HIA_CDR_0_PROC_PNTR), eip_read_word(HIA_CDR_0_STAT));
    printf("RDR0 PREP 0x%08x PROC 0x%08x (%u pkts) PROC_PNTR 0x%x STAT 0x%x\n",
            eip_read_word(HIA_RDR_0_PREP_COUNT), w, EIP_COUNT_GET_PKTS(w),
            eip_read_word(HIA_RDR_0_PROC_PNTR), eip_read_word(HIA_RDR_0_STAT));
    printf("ICE w8 0x%08x w24 0x%08x, OCE w8 0x%08x, RA_PE0 0x%08x\n",
            eip_read_word(PE_0_ICE_SCRATCH_RAM + EIP_SCR_REDIR),
            eip_read_word(PE_0_ICE_SCRATCH_RAM + EIP_SCR_TOKEN_FMT),
            eip_read_word(PE_0_OCE_SCRATCH_RAM + EIP_SCR_REDIR),
            eip_read_word(HIA_RA_PE_0_CTRL));
    /* PE 0 only: frames in/out of the engine and frames its firmware dropped */
    printf("FW in_pkt %u in_oct %u | out_pkt %u out_oct %u | drop %u\n",
            eip_read_word(PE_0_ICE_SCRATCH_RAM + EIP_SCR_IN_PKT),
            eip_read_word(PE_0_ICE_SCRATCH_RAM + EIP_SCR_IN_OCT),
            eip_read_word(PE_0_OCE_SCRATCH_RAM + EIP_SCR_OUT_PKT),
            eip_read_word(PE_0_OCE_SCRATCH_RAM + EIP_SCR_OUT_OCT),
            eip_read_word(PE_0_ICE_SCRATCH_RAM + EIP_SCR_DROP));
    /* frames seen by each EIP-197 interface: ring 0 = our CDR/RDR, 13 = inline (SHIM) */
    printf("DBG ring0 in %u out %u | inline(13) in %u out %u | pipe0 count 0x%x state 0x%x\n",
            eip_read_word(EIP197_DBG_RING_IN_COUNT_LO_0),
            eip_read_word(EIP197_DBG_RING_OUT_COUNT_LO_0),
            eip_read_word(EIP_DBG_INLINE_IN), eip_read_word(EIP_DBG_INLINE_OUT),
            eip_read_word(EIP197_DBG_PIPE_COUNT_0), eip_read_word(EIP197_DBG_PIPE_STATE_0));
#ifdef CONFIG_AXIADO_HCP_EIP_IRQ
    printf("IRQ: taken %u, wait ended by IRQ %u, by timeout %u, AIC enabled 0x%x raw 0x%x\n",
            eip.irq_count, eip.wait_irq, eip.wait_timeout,
            eip_read_word(HIA_AIC_R0_ENABLE_CTRL), eip_read_word(HIA_AIC_R0_RAW_STAT));
#endif
    printf("HIA_OPTIONS 0x%08x INLINE_CTRL 0x%08x\n",
            eip_read_word(HIA_OPTIONS), eip_read_word(HIA_INLINE_CTRL_0));
}

/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * EIP-197 internal definitions shared by eip_hw.c, eip_fw.c, eip_ring.c and
 * eip_dev.c.
 *
 * Every number that used to be hard-coded in the bare-metal sample is either
 * a named constant here, a field of struct eip_cfg (values that depend on the
 * SoC / firmware build), or computed from the geometry below.
 */
#ifndef __EIP_PRIV_H
#define __EIP_PRIV_H

#include <linux/types.h>
#include <linux/sizes.h>
#include <asm/cache.h>

#include "eip.h"
#include "shim_platform.h"
#include "axiado_hcp.h"	/* RING_INTERFACE_CNT */

/* ------------------------------------------------------------------ geometry */

#define EIP_NPE			EIP197_NOF_PE	/* processing engines */
#define EIP_PE_STRIDE		0x2000		/* PE_n register block */
#define EIP_HIA_STRIDE		0x80		/* HIA_DFE_n / HIA_DSE_n block */
#define EIP_RA_PE_STRIDE	8		/* HIA_RA_PE_n_CTRL */
#define EIP_CS_RAM_BASE		0xe0000		/* firmware / classifier RAM window */
#define EIP_FLUE_TABLES		12		/* CS_OPTIONS: lookup tables */
#define EIP_FLUE_STRIDE		0x20
#define EIP_FHASH_IV_0		0x000f68c0	/* FLUE hash IV, 4 words */

/* ---------------------------------------------------------------------- rings */

#define EIP_NRING		RING_INTERFACE_CNT
#define EIP_RING_MASK		GENMASK(EIP_NRING - 1, 0)
#define EIP_RING_STRIDE		0x1000		/* HIA_xDR_n and HIA_AIC_Rn blocks */
#define EIP_RING_SLOTS		64		/* CDR and RDR entries; more than a TCP window of frames (lwipopts.h) */
/* register of ring n, given the ring 0 name; the AIC blocks go the other way */
#define EIP_RR(reg, n)		((reg) + (n) * EIP_RING_STRIDE)
#define EIP_AIC_RR(reg, n)	((reg) - (n) * EIP_RING_STRIDE)
#define EIP_DESC_WORDS		16		/* ring stride: 12 used + padding */
#define EIP_DESC_BYTES		(EIP_DESC_WORDS * 4)
#define EIP_BUF_SIZE		2048		/* one frame buffer, TX and RX */

/* HIA_xDR_n_COUNT registers: descriptor words in bits [23:2], packets in [30:24] */
#define EIP_COUNT_WORDS(w)	((u32)(w) << 2)
#define EIP_COUNT_GET_WORDS(r)	(((r) >> 2) & 0x3fffff)
#define EIP_COUNT_PKTS(p)	((u32)(p) << 24)
#define EIP_COUNT_GET_PKTS(r)	(((r) >> 24) & 0x7f)
#define EIP_COUNT_CLEAR		BIT(31)

/* CD / RD control word 0 */
#define EIP_DESC_FIRST		BIT(23)
#define EIP_DESC_LAST		BIT(22)
#define EIP_DESC_LEN_MASK	0x1ffff
#define EIP_RD_TOKEN_WORD	4		/* result token starts here */

/* ------------------------------------------------------ inline token (TX CD) */

#define EIP_TOKEN_FLOW_TYPE	(3u << 30)	/* extended token header */
#define EIP_TOKEN_INLINE_OFFS	(0x20u << 16)	/* 32 B inline bypass offset */
#define EIP_TOKEN_APPID_SHIFT	9		/* App_Id = TDEST of the MAC */
#define EIP_TOKEN_HW_SERVICE	(0x20u << 24)	/* inline basic token builder */
#define EIP_TOKEN_ETH_HLEN	14
#define EIP_TOKEN_NEXT_HDR	6
#define EIP_TR_SMALL		2		/* low bits of a small TR pointer */
#define EIP_TR_WORDS		64
#define EIP_TR_INLINE_IFC		0xf		/* TR redirect target: inline interface */

/* --------------------------------------------------------- FLUE / TRC sizes */

#define EIP_HASH_SIZE		SZ_64K		/* FLUE hash table, aligned to its size */

/* ------------------------------------------------------------------ timeouts */

#define EIP_FW_TIMEOUT_MS	1000
#define EIP_THREAD_SETTLE_MS	1000		/* DFE released -> DSE enabled */
#define EIP_RING_SETTLE_MS	200
#define EIP_TX_TIMEOUT_MS	50
#define EIP_POLL_US		10

/* scratchpad byte offsets of the firmware configuration words */
#define EIP_SCR_REDIR		(8 * 4)
#define EIP_SCR_TOKEN_FMT	(24 * 4)
/* firmware statistics: ICE sees everything entering the engine, OCE what leaves */
#define EIP_SCR_DROP		(14 * 4)	/* lo, hi */
#define EIP_SCR_IN_OCT		(16 * 4)	/* lo, hi */
#define EIP_SCR_OUT_OCT		(18 * 4)	/* lo, hi */
#define EIP_SCR_IN_PKT		(20 * 4)
#define EIP_SCR_OUT_PKT		(21 * 4)
/* debug counters of the inline interface (ring slot 13): frames from / to the SHIM */
#define EIP_DBG_INLINE_IN	0xffbd0
#define EIP_DBG_INLINE_OUT	0xffbd8

/*
 * Values that depend on the SoC and the firmware build. They come from the
 * Rambus configuration used by the sample and the Linux driver; the bit
 * layout is in the EIP-202/206/207 register descriptions. Anything that can
 * be derived from the option registers is checked in eip_check_options().
 */
struct eip_cfg {
    /* EIP-202 HIA */
    u32 dfe_cfg;		/* data fetch: token/data buffer log2 hi/lo pairs */
    u32 dse_cfg;		/* data store: same, output side */
    u32 inline_ctrl;
    u32 mst_ctrl;		/* AXI master */
    /* EIP-206 PE */
    u32 ice_coherence;
    u32 oce_coherence;
    u32 coherent_with;
    u32 in_tbuf_thresh;
    u32 in_dbuf_thresh;
    u32 out_dbuf_thresh;
    u32 token_ctrl_stat;
    u32 token_ctrl2;
    u32 context_ctrl;
    u32 out_buf_ctrl;
    u32 ice_adapt_ctrl;
    /* EIP-207 classification */
    u32 flue_config;		/* per lookup table */
    u32 trc_freechain;
    u32 trc_params;
    u32 trc_params2;
    u32 flue_offsets;
    /* rings */
    u32 rdr_dma_cfg;
    u32 rdr_desc_size;
    u32 rdr_cfg;
    u32 cdr_dma_cfg;
    u32 cdr_desc_size;
    u32 cdr_cfg;
    u32 ra_pe_ctrl;		/* common part of HIA_RA_PE_n_CTRL (PE enable) */
    u32 tx_redirect;		/* ICE scratchpad word 8: redirect-to-inline enable, ring bit added later */
    u32 rx_redirect;		/* OCE scratchpad word 8: global redirect ring enable, ring number added later */
    u32 token_ext;		/* ICE scratchpad word 24: token format with extensions (Linux sets 1) */
    /* option registers must show at least this much hardware */
    u8 min_pes;
    u8 min_rings;
};

extern const struct eip_cfg eip_cfg;

/* ------------------------------------------------------------- DMA memory */

/*
 * Everything the engine reads or writes, in one cache-line aligned block.
 * The hash table must be aligned to its own size (FLUE index = address bits).
 * The table stays empty: with no flow rule every frame is a miss and the
 * global redirect sends it to RDR 0.
 */
struct eip_dma {
    u8 hash[EIP_HASH_SIZE];
    u32 tr_tx[EIP_TR_WORDS] __aligned(ARCH_DMA_MINALIGN);
    u32 cdr[EIP_NRING][EIP_RING_SLOTS][EIP_DESC_WORDS] __aligned(ARCH_DMA_MINALIGN);
    u32 rdr[EIP_NRING][EIP_RING_SLOTS][EIP_DESC_WORDS] __aligned(ARCH_DMA_MINALIGN);
    u8 tx_buf[EIP_RING_SLOTS][EIP_BUF_SIZE] __aligned(ARCH_DMA_MINALIGN);	/* TX uses ring 0 only */
    u8 rx_buf[EIP_NRING][EIP_RING_SLOTS][EIP_BUF_SIZE] __aligned(ARCH_DMA_MINALIGN);
} __aligned(EIP_HASH_SIZE);

struct eip_stats {
    u64 tx_pkts, tx_bytes, tx_drop;
    u64 rx_pkts, rx_bytes, rx_err;
};

struct eip_dev {
    struct eip_dma *dma;
    u32 tx_head;		/* next CDR 0 slot to fill */
    u32 tx_free;		/* free CDR 0 slots known from the last CDR_COUNT read */
    u32 rx_avail;		/* finished RDR 0 frames known from the last PROC_COUNT read */
    u32 rx_head[EIP_NRING];	/* next RDR slot the engine fills, per ring */
    struct eip_stats st;
    u32 ifc_mask;		/* RA_PE_CTRL bits of the LA + inline interfaces, from HIA_OPTIONS2 */
    bool ready;
    volatile bool rx_ready;	/* set by the ring IRQ handler */
    bool rx_dump;		/* print every received frame */
    u32 irq_count;		/* ring IRQs taken */
    u32 wait_irq;		/* eip_wait_rx() ended by the IRQ flag */
    u32 wait_timeout;		/* eip_wait_rx() ended by the timeout */
};

extern struct eip_dev eip;

/* --------------------------------------------------------------- helpers */

static inline void eip_wr_n(u32 reg, u32 stride, int n, u32 val)
{
    int i;

    for (i = 0; i < n; i++)
        eip_write_word(reg + i * stride, val);
}

void eip_dma_flush(const void *p, size_t len);
void eip_dma_inval(const void *p, size_t len);

/* eip_hw.c */
void eip_hw_config(void);		/* HIA + PE, then release the threads */
void eip_class_config(void);		/* TRC, FLUE */
/* eip_fw.c */
int eip_fw_start(void);
/* eip_ring.c */
void eip_ring_config(void);
int eip_ring_send(u8 mac_idx, const void *frame, u32 len);
int eip_ring_recv(void *buf, u32 max_len);
bool eip_ring_rx_pending(void);
/* eip_irq.c (CONFIG_AXIADO_HCP_EIP_IRQ) */
void eip_irq_init(void);
void eip_irq_arm(void);

#endif /* __EIP_PRIV_H */

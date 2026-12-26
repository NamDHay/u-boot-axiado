// SPDX-License-Identifier: GPL-2.0+
/*
 * EIP-197 rings: all EIP_NRING CDR/RDR pairs are set up. CDR 0 carries the
 * frames to send; the global redirect hands every received frame to RDR 0, the
 * other RDRs only fill if a flow rule points at them. No rule is installed, so
 * RX reads RDR 0 only.
 *
 * TX: command descriptor with an inline token that points at a bypass
 *     transform record; the record redirects the frame to the inline
 *     interface, i.e. to the MAC picked by App_Id/TDEST (see shim_eip_config.c).
 * RX: the SHIM prepends its inline command token (lookup mode, pointer
 *     0xFFFFFFFC), the flow lookup misses, and the global redirect hands the
 *     frame to RDR 0. Static-record RX (sample bypass mode) was tried on the
 *     board: it bounced the frames back out of the inline interface.
 *
 * Counters are in descriptor words (see EIP_COUNT_*): writing CDR_COUNT /
 * RDR_PREP_COUNT hands descriptors to the engine; reading CDR_COUNT gives the
 * descriptors it has not fetched yet; RDR_PROC_COUNT counts finished frames
 * that software acknowledges by writing the same amounts back.
 */
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/iopoll.h>
#include <linux/string.h>
#include <display_options.h>

#include "eip_priv.h"

#define EIP_RING		0	/* TX ring, and the global redirect target for RX */

/* ---------------------------------------------------------- transform record */

/*
 * Bypass transform record: no crypto, redirect the frame to the inline
 * interface. Same words as the Linux driver (eip_build_tx_tr) and the sample.
 */
#define EIP_TR_W0_BYPASS	0x00000100
#define EIP_TR_W48_TOKEN_HDR	0x00020000
#define EIP_TR_W49_REDIRECT	(BIT(11) | (EIP_TR_INLINE_IFC << 12))	/* 0xF800 */
#define EIP_TR_W51_CTX_REF	0xFFFFFFFF	/* no context reuse */
#define EIP_TR_W52_PROTO	0x00240000
#define EIP_TR_W54		0xD0060000
#define EIP_TR_W55		0xE156003F

static void eip_tx_tr_build(u32 *tr)
{
    memset(tr, 0, EIP_TR_WORDS * sizeof(u32));
    tr[0] = EIP_TR_W0_BYPASS;
    tr[48] = EIP_TR_W48_TOKEN_HDR;
    tr[49] = EIP_TR_W49_REDIRECT;
    tr[51] = EIP_TR_W51_CTX_REF;
    tr[52] = EIP_TR_W52_PROTO;
    tr[54] = EIP_TR_W54;
    tr[55] = EIP_TR_W55;
}

/* ---------------------------------------------------------------- descriptors */

/* The MAC's App_Id is its TDEST; the 10G MAC (0) uses MAC_10G_APPID. */
static u32 eip_app_id(u8 mac_idx)
{
    return mac_idx ? mac_idx : MAC_10G_APPID;
}

/* Command descriptor: 6 control words, then the 6-word inline token. */
static void eip_cd_fill(u32 *cd, const void *pkt, u32 len, u8 mac_idx)
{
    memset(cd, 0, EIP_DESC_BYTES);
    cd[0] = EIP_DESC_FIRST | EIP_DESC_LAST | (len & EIP_DESC_LEN_MASK);
    cd[2] = lower_32_bits((ulong)pkt);

    cd[6] = EIP_TOKEN_FLOW_TYPE | (len & 0xffff);
    cd[7] = EIP_TOKEN_INLINE_OFFS | (eip_app_id(mac_idx) << EIP_TOKEN_APPID_SHIFT);
    cd[8] = lower_32_bits((ulong)eip.dma->tr_tx) | EIP_TR_SMALL;
    cd[9] = 0;
    cd[10] = EIP_TOKEN_HW_SERVICE;
    cd[11] = (EIP_TOKEN_ETH_HLEN << 8) | (EIP_TOKEN_NEXT_HDR << 16);
}

/* Result descriptor: one empty receive buffer. */
static void eip_rd_fill(u32 *rd, const void *buf)
{
    memset(rd, 0, EIP_DESC_BYTES);
    rd[0] = EIP_DESC_FIRST | EIP_DESC_LAST | EIP_BUF_SIZE;
    rd[1] = BIT(24);
    rd[2] = lower_32_bits((ulong)buf);
}

/* ---------------------------------------------------------------- ring setup */

static void eip_one_ring_config(int r)
{
    struct eip_dma *d = eip.dma;
    u32 ring_bytes = EIP_RING_SLOTS * EIP_DESC_BYTES;
    int i;

    for (i = 0; i < EIP_RING_SLOTS; i++)
        eip_rd_fill(d->rdr[r][i], d->rx_buf[r][i]);

    /* RDR r */
    eip_write_word(EIP_RR(HIA_RDR_0_DMA_CFG, r), eip_cfg.rdr_dma_cfg);
    eip_write_word(EIP_RR(HIA_RDR_0_DATA_BASE_ADDR_LO, r), 0);
    eip_write_word(EIP_RR(HIA_RDR_0_RING_BASE_ADDR_LO, r), lower_32_bits((ulong)d->rdr[r]));
    eip_write_word(EIP_RR(HIA_RDR_0_RING_SIZE, r), ring_bytes);
    eip_write_word(EIP_RR(HIA_RDR_0_DESC_SIZE, r), eip_cfg.rdr_desc_size);
    eip_write_word(EIP_RR(HIA_RDR_0_CFG, r), eip_cfg.rdr_cfg);
    eip_write_word(EIP_RR(HIA_RDR_0_PREP_COUNT, r), EIP_COUNT_CLEAR);
    eip_write_word(EIP_RR(HIA_RDR_0_PROC_COUNT, r), EIP_COUNT_CLEAR);
    eip_write_word(EIP_RR(HIA_RDR_0_PREP_PNTR, r), 0);
    eip_write_word(EIP_RR(HIA_RDR_0_PROC_PNTR, r), 0);
    eip_write_word(EIP_RR(HIA_RDR_0_THRESH, r), 0);
    eip_write_word(EIP_RR(HIA_RDR_0_STAT, r), 0xff);

    /* CDR r */
    eip_write_word(EIP_RR(HIA_CDR_0_DATA_BASE_ADDR_LO, r), 0);
    eip_write_word(EIP_RR(HIA_CDR_0_ATOK_BASE_ADDR_LO, r), 0);
    eip_write_word(EIP_RR(HIA_CDR_0_CFG, r), 0);
    eip_write_word(EIP_RR(HIA_CDR_0_COUNT, r), EIP_COUNT_CLEAR);
    eip_write_word(EIP_RR(HIA_CDR_0_PREP_PNTR, r), 0);
    eip_write_word(EIP_RR(HIA_CDR_0_PROC_PNTR, r), 0);
    eip_write_word(EIP_RR(HIA_CDR_0_RING_SIZE, r), ring_bytes);
    eip_write_word(EIP_RR(HIA_CDR_0_RING_BASE_ADDR_LO, r), lower_32_bits((ulong)d->cdr[r]));
    eip_write_word(EIP_RR(HIA_CDR_0_PROC_COUNT, r), EIP_COUNT_CLEAR);
    eip_write_word(EIP_RR(HIA_CDR_0_DMA_CFG, r), eip_cfg.cdr_dma_cfg);
    eip_write_word(EIP_RR(HIA_CDR_0_DESC_SIZE, r), eip_cfg.cdr_desc_size);
    eip_write_word(EIP_RR(HIA_CDR_0_STAT, r), 0x3f);
    eip_write_word(EIP_RR(HIA_CDR_0_CFG, r), eip_cfg.cdr_cfg);

    eip.rx_head[r] = 0;
}

void eip_ring_config(void)
{
    struct eip_dma *d = eip.dma;
    int r;

    eip_tx_tr_build(d->tr_tx);
    for (r = 0; r < EIP_NRING; r++)
        eip_one_ring_config(r);
    eip_dma_flush(d, sizeof(*d));

    /* every PE: inline + look-aside interface, results from every CDR */
    eip_wr_n(HIA_RA_PE_0_CTRL, EIP_RA_PE_STRIDE, EIP_NPE,
             eip_cfg.ra_pe_ctrl | EIP_RING_MASK | eip.ifc_mask);
    /* ICE word 8: transform-record redirect (CDR -> inline interface), TX */
    eip_wr_n(PE_0_ICE_SCRATCH_RAM + EIP_SCR_REDIR, EIP_PE_STRIDE, EIP_NPE,
             eip_cfg.tx_redirect | EIP_RING_MASK);
    /* OCE word 8: global redirect ring, where RX frames without a flow go */
    eip_wr_n(PE_0_OCE_SCRATCH_RAM + EIP_SCR_REDIR, EIP_PE_STRIDE, EIP_NPE,
             eip_cfg.rx_redirect | EIP_RING);
    /* ICE word 24: token format, as eip207_global_firmware_configure() */
    eip_wr_n(PE_0_ICE_SCRATCH_RAM + EIP_SCR_TOKEN_FMT, EIP_PE_STRIDE, EIP_NPE,
             eip_cfg.token_ext);

    /* FLUE: empty hash table, transform records at tr_tx */
    eip_write_word(FLUE_CACHEBASE_0_LO, lower_32_bits((ulong)d->tr_tx));
    eip_write_word(FLUE_HASHBASE_0_LO, lower_32_bits((ulong)d->hash));

    eip.tx_head = 0;
    eip.tx_free = 0;
    eip.rx_avail = 0;

    mdelay(EIP_RING_SETTLE_MS);

    /* all but one result descriptor: see eip_ring_recv() */
    for (r = 0; r < EIP_NRING; r++)
        eip_write_word(EIP_RR(HIA_RDR_0_PREP_COUNT, r),
                       EIP_COUNT_WORDS((EIP_RING_SLOTS - 1) * EIP_DESC_WORDS));
}

/* ------------------------------------------------------------------------ TX */

int eip_ring_send(u8 mac_idx, const void *frame, u32 len)
{
    struct eip_dma *d = eip.dma;
    u32 slot = eip.tx_head, fill;
    int ret;

    if (!len || len > EIP_BUF_SIZE)
        return -EINVAL;

    /* a slot is free again once the engine has fetched its descriptor */
    if (!eip.tx_free) {
        ret = read_poll_timeout(eip_read_word, fill,
                                EIP_COUNT_GET_WORDS(fill) / EIP_DESC_WORDS <
                                EIP_RING_SLOTS - 1,
                                EIP_POLL_US, EIP_TX_TIMEOUT_MS * 1000,
                                HIA_CDR_0_COUNT);
        if (ret) {
            printf("EIP TX ring full (CDR_COUNT 0x%x)\n", fill);
            eip.st.tx_drop++;
            return ret;
        }
        eip.tx_free = EIP_RING_SLOTS - 1 - EIP_COUNT_GET_WORDS(fill) / EIP_DESC_WORDS;
    }

    memcpy(d->tx_buf[slot], frame, len);
    eip_cd_fill(d->cdr[EIP_RING][slot], d->tx_buf[slot], len, mac_idx);
    eip_dma_flush(d->tx_buf[slot], len);
    eip_dma_flush(d->cdr[EIP_RING][slot], EIP_DESC_BYTES);

    eip_write_word(HIA_CDR_0_COUNT, EIP_COUNT_WORDS(EIP_DESC_WORDS));
    eip.tx_head = (slot + 1) % EIP_RING_SLOTS;
    eip.tx_free--;

    eip.st.tx_pkts++;
    eip.st.tx_bytes += len;
    return 0;
}

/* ------------------------------------------------------------------------ RX */

/* The register is read only once the frames of the last read are used up. */
bool eip_ring_rx_pending(void)
{
    if (!eip.rx_avail)
        eip.rx_avail = EIP_COUNT_GET_PKTS(eip_read_word(HIA_RDR_0_PROC_COUNT));
    return eip.rx_avail;
}

/*
 * Take the oldest finished frame. The slot's descriptor is restored and handed
 * back right away, so the engine always sees EIP_RING_SLOTS - 1 empty
 * descriptors and the slot it re-exposes (the previous one) is already valid.
 */
int eip_ring_recv(void *buf, u32 max_len)
{
    struct eip_dma *d = eip.dma;
    int r = EIP_RING;
    u32 slot, len;
    u32 *rd;
    int ret = 0;

    if (!eip_ring_rx_pending())
        return 0;
    slot = eip.rx_head[r];
    rd = d->rdr[r][slot];

    eip_dma_inval(rd, EIP_DESC_BYTES);

    len = rd[EIP_RD_TOKEN_WORD] & EIP_DESC_LEN_MASK;	/* result token: packet length */
    if (!len)
        len = rd[0] & EIP_DESC_LEN_MASK;		/* RD: bytes written */
    eip_dma_inval(d->rx_buf[r][slot], min_t(u32, len, EIP_BUF_SIZE));

    if (eip.rx_dump) {
        printf("EIP RX ring %d slot %u len %u (RD words, then payload)\n", r, slot, len);
        print_buffer((ulong)rd, rd, 4, EIP_DESC_WORDS, 4);
        if (len && len <= EIP_BUF_SIZE)
            print_buffer((ulong)d->rx_buf[r][slot], d->rx_buf[r][slot], 1, len, 16);
    }

    if (!len || len > EIP_BUF_SIZE || len > max_len) {
        eip.st.rx_err++;
        ret = -EMSGSIZE;
    } else {
        memcpy(buf, d->rx_buf[r][slot], len);
        eip.st.rx_pkts++;
        eip.st.rx_bytes += len;
        ret = len;
    }

    eip_rd_fill(rd, d->rx_buf[r][slot]);
    eip_dma_flush(rd, EIP_DESC_BYTES);
    eip_write_word(EIP_RR(HIA_RDR_0_PROC_COUNT, r),
                   EIP_COUNT_WORDS(EIP_DESC_WORDS) | EIP_COUNT_PKTS(1));
    eip_write_word(EIP_RR(HIA_RDR_0_PREP_COUNT, r), EIP_COUNT_WORDS(EIP_DESC_WORDS));
    eip.rx_head[r] = (slot + 1) % EIP_RING_SLOTS;
    eip.rx_avail--;

    return ret;
}

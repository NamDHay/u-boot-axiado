// SPDX-License-Identifier: GPL-2.0+
/*
 * EIP-197 hardware configuration: HIA (EIP-202), processing engines (EIP-206 /
 * EIP-96) and the classification engine (EIP-207: TRC and FLUE).
 *
 * Register values come from struct eip_cfg; the order follows the validated
 * Rambus sequence (sample eth_eip_202/206/207_config.c, Linux
 * adapter_global_eip207.c) and must be kept.
 */
#include <linux/delay.h>

#include "eip_priv.h"
#include "eip_197_global_firmware.h"

/* Values validated on the AX3000 / AX3005 EIP-197 (EIP197_OPTIONS 0xB7CBB948). */
const struct eip_cfg eip_cfg = {
    .dfe_cfg         = 0xA7050905,
    .dse_cfg         = 0xa002ca09,
    .inline_ctrl     = 0x805a9000,
    .mst_ctrl        = 0xFE000044,
    .ice_coherence   = 0x7d0a3820,
    .oce_coherence   = 0x59000000,
    .coherent_with   = 0xffffffff,
    .in_tbuf_thresh  = 0x0000750e,	/* max/min log2 = DFE token pair 7/5 */
    .in_dbuf_thresh  = 0x00009500,	/* DFE data pair 9/5 */
    .out_dbuf_thresh = 0x000000a9,	/* DSE data pair 10/9 */
    .token_ctrl_stat = 0x00434004,
    .token_ctrl2     = 0x3,
    .context_ctrl    = 0x0000023e,
    .out_buf_ctrl    = 0x40000000,
    .ice_adapt_ctrl  = 0xc0de3800,	/* 0xC0DE key + max packet size */
    .flue_config     = 0xC701005C,
    .trc_freechain   = 0x008f0000,	/* head 0, tail 143: 144 records */
    .trc_params      = 0x01400450,
    .trc_params2     = 0x01001c90,
    .flue_offsets    = 0x04000000,
    .rdr_dma_cfg     = 0x11c00000,
    .rdr_desc_size   = 0x8010000c,	/* 64-bit, 12 words used, offset 16 */
    .rdr_cfg         = 0x804c0130,	/* ownership write, fetch 19 descriptors */
    .cdr_dma_cfg     = 0x01000000,
    .cdr_desc_size   = 0xc010000c,	/* 64-bit, ACD present */
    .cdr_cfg         = 0x00f00140,
    .ra_pe_ctrl      = 0x40000000,
    .tx_redirect     = BIT(15),		/* inline interface; CDR bit added later */
    .rx_redirect     = BIT(16),		/* redirect ring enable; ring number added later */
    .token_ext       = 1,
    .min_pes         = EIP_NPE,
    .min_rings       = EIP_NRING,
};

/* ------------------------------------------------------------ EIP-202 / 206 */

static void eip_clear_dropped_stats(void)
{
    int pe;

    for (pe = 0; pe < EIP_NPE; pe++) {
        u32 ctl = PE_0_ICE_SCRATCH_CTRL + pe * EIP_PE_STRIDE;
        u32 loc = 0x000a0838 + pe * EIP_PE_STRIDE;	/* dropped-packet counters */

        eip_write_word(ctl, 0x1f000000);
        eip_write_word(loc, 0);
        eip_write_word(loc + 4, 0);
        eip_write_word(ctl, 0x01000000);
    }
}

static void eip_hia_config(void)
{
    eip_wr_n(HIA_DFE_0_CFG, EIP_HIA_STRIDE, EIP_NPE, eip_cfg.dfe_cfg);
    eip_wr_n(HIA_DSE_0_CFG, EIP_HIA_STRIDE, EIP_NPE, eip_cfg.dse_cfg);
    eip_write_word(HIA_INLINE_CTRL_0, eip_cfg.inline_ctrl);
    eip_write_word(HIA_MST_CTRL, eip_cfg.mst_ctrl);
}

static void eip_pe_config(void)
{
    eip_write_word(EIP197_PIPE0_ICE_COHERENCE_CTRL, eip_cfg.ice_coherence);
    eip_write_word(EIP197_PIPE0_OCE_COHERENCE_CTRL, eip_cfg.oce_coherence);
    eip_write_word(EIP197_PIPE0_COHERENT_WITH, eip_cfg.coherent_with);

    eip_wr_n(PE_0_ICE_PUTF_CTRL, EIP_PE_STRIDE, EIP_NPE, 0x3);
    eip_wr_n(PE_0_ICE_PPTF_CTRL, EIP_PE_STRIDE, EIP_NPE, 0x0);
    eip_wr_n(PE_0_IN_TBUF_THRESH, EIP_PE_STRIDE, EIP_NPE, eip_cfg.in_tbuf_thresh);
    eip_wr_n(PE_0_IN_DBUF_THRESH, EIP_PE_STRIDE, EIP_NPE, eip_cfg.in_dbuf_thresh);
    eip_wr_n(PE_0_OUT_DBUF_THRESH, EIP_PE_STRIDE, EIP_NPE, eip_cfg.out_dbuf_thresh);

    /* EIP-96 core */
    eip_wr_n(PE_0_EIP96_TOKEN_CTRL_STAT, EIP_PE_STRIDE, EIP_NPE, eip_cfg.token_ctrl_stat);
    eip_wr_n(PE_0_EIP96_TOKEN_CTRL2, EIP_PE_STRIDE, EIP_NPE, eip_cfg.token_ctrl2);
    eip_wr_n(PE_0_EIP96_CONTEXT_CTRL, EIP_PE_STRIDE, EIP_NPE, eip_cfg.context_ctrl);
    eip_wr_n(PE_0_EIP96_OUT_BUF_CTRL, EIP_PE_STRIDE, EIP_NPE, 0);
    eip_wr_n(PE_0_EIP96_OUT_BUF_CTRL, EIP_PE_STRIDE, EIP_NPE, eip_cfg.out_buf_ctrl);
    eip_wr_n(PE_0_EIP96_TOKEN_CTRL_STAT, EIP_PE_STRIDE, EIP_NPE, eip_cfg.token_ctrl_stat);
    eip_wr_n(PE_0_EIP96_ECN_ERR_CFG, EIP_PE_STRIDE, EIP_NPE, 0);

    eip_wr_n(PE_0_ICE_ADAPT_CTRL, EIP_PE_STRIDE, EIP_NPE, eip_cfg.ice_adapt_ctrl);
}

/* Release the DFE/DSE reset threads, enable the PEs, then enable DSE processing. */
static void eip_pe_threads(void)
{
    eip_wr_n(HIA_DFE_0_THR_CTRL, EIP_HIA_STRIDE, EIP_NPE, 0x80000000);
    eip_wr_n(HIA_DSE_0_THR_CTRL, EIP_HIA_STRIDE, EIP_NPE, 0x80000000);
    eip_wr_n(HIA_RA_PE_0_CTRL, EIP_RA_PE_STRIDE, EIP_NPE, 0x40000000);
    eip_wr_n(HIA_DFE_0_THR_CTRL, EIP_HIA_STRIDE, EIP_NPE, 0x0);
    mdelay(EIP_THREAD_SETTLE_MS);
    eip_wr_n(HIA_DSE_0_THR_CTRL, EIP_HIA_STRIDE, EIP_NPE, 0x40000040);
}

void eip_hw_config(void)
{
    eip_clear_dropped_stats();
    eip_hia_config();
    eip_pe_config();
    eip_pe_threads();
}

/* ---------------------------------------------------------------- EIP-207 */

/*
 * Classification for plain bypass: lookup tables on, TRC set up, hash table
 * empty. Crypto (DRBG, hash records, SA) is not needed and not configured.
 */
void eip_class_config(void)
{
    static const u32 iv[4] = { IV_0, IV_1, IV_2, IV_3 };
    u32 i;

    /* all four interface-classifier LUT entries use table 0, then enable the tables */
    eip_write_word(FLUE_IFC_LUT_0, 0);
    eip_write_word(FLUE_IFC_LUT_1, 0);
    eip_write_word(FLUE_IFC_LUT_2, 0);
    eip_write_word(FLUE_IFC_LUT_3, 0);
    eip_wr_n(FLUE_CONFIG_0, EIP_FLUE_STRIDE, EIP_FLUE_TABLES, eip_cfg.flue_config);

#ifdef CONFIG_AXIADO_AX3000
    /* TRC admin RAM image (free chain of records) */
    eip_write_word(CS_RAM_CTRL, 0x10);
    eip_write_word(TRC_0_PARAMS, 0x1);
    for (i = 0; i < 1088; i++)
        eip_write_word(EIP_CS_RAM_BASE + i * 4, ram_data_arr[i]);
    eip_write_word(CS_RAM_CTRL, 0);
    eip_write_word(TRC_0_FREECHAIN, eip_cfg.trc_freechain);
    eip_write_word(TRC_0_PARAMS2, eip_cfg.trc_params2);
    eip_write_word(TRC_0_PARAMS, eip_cfg.trc_params);
#endif

    for (i = 0; i < 4; i++)
        eip_write_word(EIP_FHASH_IV_0 + i * 4, iv[i]);
    eip_write_word(FLUE_OFFSETS, eip_cfg.flue_offsets);
}

// SPDX-License-Identifier: GPL-2.0+
/*
 * EIP-197 ring RX interrupts, one per RDR (same sources as eip_linux/eip/interrupt.c).
 *
 * Linux: the ring IRQ handler acks the RDR status, masks the AIC source and
 * hands the work to NAPI; the poll loop unmasks it again once the ring is
 * drained. Here the handler does the same and sets a flag; eip_wait_rx()
 * plays the NAPI part and re-arms the source before it sleeps, so the source
 * stays masked while frames are being processed (no storm).
 *
 *   RDRn STAT      0x8083C + n * 0x1000  bit 4 = threshold IRQ, write 1 to clear
 *   RDRn THRESH    0x80828 + n * 0x1000  processed-descriptor words that raise the IRQ
 *   AIC Rn ENABLE  0x9E808 - n * 0x1000  source bit 2n+1 = RDRn (2n = CDRn, not used)
 *   AIC Rn CLEAR   0x9E814 - n * 0x1000  write 1 to mask the source
 * (bit position as in eip_linux enable_rdr_irq(), only checked on ring 0)
 *
 * The AIC polarity/type registers stay at their reset value (active-low
 * level), which is what the Linux adapter configures for the ring sources.
 */
#include <irq_func.h>

#include "axiado_hcp.h"
#include "eip_priv.h"

#define EIP_AIC_RDR(r)		BIT(2 * (r) + 1)
#define EIP_RDR_STAT_THRESH	BIT(4)

static const u16 eip_ring_irq[EIP_NRING] = {
	EIP_RING_0_IRQ_NUM, EIP_RING_1_IRQ_NUM, EIP_RING_2_IRQ_NUM, EIP_RING_3_IRQ_NUM,
#ifdef CONFIG_AXIADO_AX3005
	EIP_RING_4_IRQ_NUM, EIP_RING_5_IRQ_NUM, EIP_RING_6_IRQ_NUM, EIP_RING_7_IRQ_NUM,
	EIP_RING_8_IRQ_NUM, EIP_RING_9_IRQ_NUM, EIP_RING_10_IRQ_NUM, EIP_RING_11_IRQ_NUM,
#endif
};

static void eip_ring_irq_handler(void *arg)
{
    int r = (ulong)arg;

    eip_write_word(EIP_RR(HIA_RDR_0_STAT, r), EIP_RDR_STAT_THRESH);	/* ack */
    eip_write_word(EIP_AIC_RR(HIA_AIC_R0_ENABLE_CLR, r), EIP_AIC_RDR(r));	/* mask until re-armed */
    eip.irq_count++;
    eip.rx_ready = true;
}

/* Unmask every RDR source: IRQ once the engine has finished one descriptor. */
void eip_irq_arm(void)
{
    int r;

    for (r = 0; r < EIP_NRING; r++) {
        u32 en = EIP_AIC_RR(HIA_AIC_R0_ENABLE_CTRL, r);

        eip_write_word(EIP_RR(HIA_RDR_0_THRESH, r), EIP_DESC_WORDS);
        eip_write_word(EIP_RR(HIA_RDR_0_STAT, r), EIP_RDR_STAT_THRESH);
        eip_write_word(en, eip_read_word(en) | EIP_AIC_RDR(r));
    }
}

void eip_irq_init(void)
{
    int r;

    for (r = 0; r < EIP_NRING; r++)
        irq_install_handler(IRQ_VEC(eip_ring_irq[r], IRQ_TRIGGER_LEVEL),
                            eip_ring_irq_handler, (void *)(ulong)r);
}

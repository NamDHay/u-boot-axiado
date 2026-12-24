// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>
#include <asm/io.h>
#include <linux/printk.h>
#include <linux/delay.h>
#include <malloc.h>
#include <irq_func.h>
#include <display_options.h>

#include "ax_diag.h"
#include "ax_mailbox.h"
#include "axiado_mailbox.h"

#define CHAN_STRIDE   0x4
#define TX_REG_STRIDE 0x40
#define RX_REG_STRIDE 0x30

struct ax_mbx_priv {
	void __iomem *mbox;
	void __iomem *csr;
};

struct axiado_channel_data {
    struct ax_mbx_priv tx;
    struct ax_mbx_priv rx;

	void *rx_buffer;

	int irq;
	uint chan_msg_size;
	uint channel_num;
	uint chan_state;
	char name[16];
};

/* mailbox side: one instance per TX/RX pair, kept in ctrl->priv */
struct axiado_mbox_priv {
	void __iomem *tx_base;
	void __iomem *rx_base;
	uint msg_size;
	u8 num_chans;
	struct axiado_channel_data *ch_data;	/* only between request() and free() */
};

#define AXIADO_MBOX_MSG_SIZE	0x100
#define AXIADO_MBOX_NUM_CHANS	12


static int axiado_mbox_check_chan(struct axiado_mbox_priv *p, uint chan)
{
    if (!p->ch_data) {
        printf("mailbox: not initialised (run init first)\n");
        return -ENODEV;
    }
    if (chan >= p->num_chans) {
        printf("mailbox: invalid channel %u (0..%u)\n", chan,
                p->num_chans - 1);
        return -EINVAL;
    }
    return 0;
}

static void axiado_rx_thread(void *arg)
{
    struct axiado_channel_data *priv = arg;
    void __iomem *data_reg;
    int num_words;
    u32 *word_data;

    if (readl(priv->rx.csr) & BIT(0))
        return;

    data_reg = priv->rx.mbox;
    word_data = (u32 *)priv->rx_buffer;
    num_words = priv->chan_msg_size / sizeof(u32);

    while (num_words--) {
        if (readl(priv->rx.csr) & BIT(0))
            break;

        *word_data = readl(data_reg);

        word_data++;
    }
}

static int axiado_mailbox_probe(struct ax_mbox_ctrl *c)
{
    struct axiado_mbox_priv *mb = c->priv;

    mb->tx_base = c->base;
    mb->rx_base = c->base2;
    mb->msg_size = AXIADO_MBOX_MSG_SIZE;
    mb->num_chans = AXIADO_MBOX_NUM_CHANS;

    return mb->rx_base ? 0 : -ENODEV;
}

static int axiado_mailbox_request(struct ax_mbox_ctrl *c)
{
    struct axiado_mbox_priv *mb = c->priv;
    struct axiado_channel_data *ch_data;
    unsigned int i;

    printf("%s\n", __func__);
    printf("\ttx_base=0x%8p,\n\trx_base=0x%8p\n",
            mb->tx_base,
            mb->rx_base);

    printf("\tnum_chans=%d,\n\tmsg_size=%d\n",
            mb->num_chans,
            mb->msg_size);

    if (mb->ch_data) {
        printf("%s: already requested\n", __func__);
        return -EBUSY;
    }

    ch_data = calloc(mb->num_chans, sizeof(*ch_data));
    if (!ch_data)
        return -ENOMEM;
    mb->ch_data = ch_data;

    /* One msg_size RX buffer per channel, filled by axiado_rx_thread() */
    for (i = 0; i < mb->num_chans; i++) {
        ch_data[i].rx_buffer = calloc(1, mb->msg_size);
        if (!ch_data[i].rx_buffer) {
            while (i--)
                free(ch_data[i].rx_buffer);
            free(ch_data);
            mb->ch_data = NULL;
            return -ENOMEM;
        }
    }

    for (i = 0; i < mb->num_chans; i++) {
        ch_data[i].tx.mbox = mb->tx_base + (i * CHAN_STRIDE);
        ch_data[i].tx.csr = mb->tx_base + TX_REG_STRIDE + (i * CHAN_STRIDE);

        ch_data[i].rx.mbox = mb->rx_base + (i * CHAN_STRIDE);
        ch_data[i].rx.csr = mb->rx_base + RX_REG_STRIDE + (i * CHAN_STRIDE);

        ch_data[i].irq = c->desc->irq + i;

        irq_install_handler(IRQ_VEC(ch_data[i].irq, IRQ_TRIGGER_LEVEL), axiado_rx_thread, &ch_data[i]);

        printf("RX chan %d → irq %d\n", i, ch_data[i].irq);
        ch_data[i].channel_num = i;
        ch_data[i].chan_state = 0;
        ch_data[i].chan_msg_size = mb->msg_size;
        snprintf(ch_data[i].name, sizeof(ch_data[i].name), "chan-%d", i);
    }

    return 0;
}

static int axiado_mailbox_free(struct ax_mbox_ctrl *c)
{
    struct axiado_mbox_priv *mb = c->priv;
    struct axiado_channel_data *ch_data = mb->ch_data;
    unsigned int i;

    if (!ch_data)
        return 0;

    /* Stop the RX handlers before their buffers go away */
    for (i = 0; i < mb->num_chans; i++) {
        irq_free_handler(IRQ_VEC(ch_data[i].irq, IRQ_TRIGGER_LEVEL));
        free(ch_data[i].rx_buffer);
    }

    free(ch_data);
    mb->ch_data = NULL;

    return 0;
}

static int axiado_mailbox_startup(struct ax_mbox_ctrl *c, uint chan)
{
    struct axiado_mbox_priv *mb = c->priv;
    struct axiado_channel_data *priv = mb->ch_data;
    int ret = axiado_mbox_check_chan(mb, chan);

    if (ret)
        return ret;

    printf("Startup called for channel %s\n", priv[chan].name);
    priv[chan].chan_state = 0;
    writel(BIT(5), priv[chan].tx.csr);
    writel(BIT(5), priv[chan].rx.csr);
    return 0;
}

static int axiado_mailbox_shutdown(struct ax_mbox_ctrl *c, uint chan)
{
    struct axiado_mbox_priv *mb = c->priv;
    struct axiado_channel_data *priv = mb->ch_data;
    int ret = axiado_mbox_check_chan(mb, chan);

    if (ret)
        return ret;

    printf("Shutdown called for channel %s\n", priv[chan].name);
    priv[chan].chan_state = 0;
    writel(BIT(5), priv[chan].tx.csr);
    writel(BIT(5), priv[chan].rx.csr);
    return 0;
}

static int axiado_mailbox_send(struct ax_mbox_ctrl *c, uint chan, const void *data)
{
    struct axiado_mbox_priv *mb = c->priv;
    struct axiado_channel_data *priv = mb->ch_data;
    void __iomem *data_reg;
    u32 *word_data;
    int num_words;
    u32 actual_len;
    u32 actual_words;
    u32 max_words = mb->msg_size / sizeof(u32);
    int ret = axiado_mbox_check_chan(mb, chan);

    if (ret)
        return ret;

    printf("Sending on %s\n", priv[chan].name);

    if (readl(priv->tx.csr) & BIT(2))
        writel(BIT(2), priv->tx.csr);

    if (!(readl(priv->tx.csr) & BIT(0))) {
        printf("%s: %s last data has not finished\n", __func__, priv[chan].name);
        return -EBUSY;
    }

    actual_len = le32_to_cpu(*((u32 *)data));

    if (actual_len == 0 || actual_len > mb->msg_size)
        actual_len = mb->msg_size;

    actual_words = min_t(u32,
            (actual_len + sizeof(u32) - 1) / sizeof(u32),
            max_words);

    for (data_reg = priv->tx.mbox,
            num_words = actual_words,
            word_data = (u32 *)data;
            num_words; num_words--, word_data++)
        writel(*word_data, data_reg);

    printf("%s: %s sent\n", __func__, priv[chan].name);

    return 0;
}

static int axiado_mailbox_recv(struct ax_mbox_ctrl *c, uint chan, void *data, ulong timeout_ms)
{
    struct axiado_mbox_priv *mb = c->priv;
    struct axiado_channel_data *priv = mb->ch_data;
    int ret = axiado_mbox_check_chan(mb, chan);

    if (ret)
        return ret;

    printf("Receiving on %s\n", priv[chan].name);

    print_buffer(0,
            priv[chan].rx_buffer,
            sizeof(u32),
            priv[chan].chan_msg_size / sizeof(u32),
            4);

    if (data)
        memcpy(data,
                priv[chan].rx_buffer,
                priv[chan].chan_msg_size);

    return 0;
}

static const struct ax_mbox_ops axiado_mailbox_ops = {
    .probe = axiado_mailbox_probe,
    .request = axiado_mailbox_request,
    .free = axiado_mailbox_free,
    .startup = axiado_mailbox_startup,
    .shutdown = axiado_mailbox_shutdown,
    .send = axiado_mailbox_send,
    .recv = axiado_mailbox_recv,
};

const struct ax_mbox_driver axiado_mailbox_driver = {
    .name = "axiado-mbox",
    .ops = &axiado_mailbox_ops,
    .priv_size = sizeof(struct axiado_mbox_priv),
};

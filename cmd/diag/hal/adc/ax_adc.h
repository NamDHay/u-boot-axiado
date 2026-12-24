// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __AX_ADC_H
#define __AX_ADC_H

#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <stdbool.h>

enum AX_ADC_ERR {
    AX_ADC_ERR_NONE          = 0x00,
    AX_ADC_ERR_INIT          = 0x01,
    AX_ADC_ERR_TIMEOUT       = 0x02,
    AX_ADC_ERR_CHANNEL       = 0x03,
    AX_ADC_ERR_DATA_RANGE    = 0x04,
    AX_ADC_ERR_DATA_STUCK    = 0x05,
    AX_ADC_ERR_REFERENCE     = 0x06,
    AX_ADC_ERR_COMM          = 0x07,
};

/*
 * HAL ops return 0 on success or a negative AX_ADC_ERR code (-AX_ADC_ERR_x).
 * The wrappers below return -ENOSYS when the op is not provided.
 */
static inline const char *ax_adc_err_str(int err)
{
	switch (err < 0 ? -err : err) {
	case AX_ADC_ERR_NONE:		return "OK";
	case AX_ADC_ERR_INIT:		return "init failed";
	case AX_ADC_ERR_TIMEOUT:	return "timeout";
	case AX_ADC_ERR_CHANNEL:	return "invalid/inactive channel";
	case AX_ADC_ERR_DATA_RANGE:	return "data out of range";
	case AX_ADC_ERR_DATA_STUCK:	return "data stuck";
	case AX_ADC_ERR_REFERENCE:	return "reference error";
	case AX_ADC_ERR_COMM:		return "communication error";
	default:
		return err == -ENOSYS ? "not supported" : "unknown error";
	}
}


#define AX_ADC_MAX	5

struct ax_adc_ctrl;
struct ax_adc_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_adc_driver {
	const char *name;
	const struct ax_adc_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_adc_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_adc_driver *drv;
};

/* Runtime instance */
struct ax_adc_ctrl {
	const struct ax_adc_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_ADC_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_adc_desc, adc_##_id, ax_adc_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_adc_ctrl *ax_adc_get(uint id);	/* NULL: no controller/driver */
int ax_adc_list(void);				/* print id -> driver map */

#define AX_ADC_CALL(id, op, ...)					\
({								\
	struct ax_adc_ctrl *__c = ax_adc_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

/* Instances: the SAR ADC, then one per temperature sensor (PMON) */
#define AX_ADC_SAR		0
#define AX_ADC_TS(n)		(1 + (n))
#define AX_TSADC_CHANNELS	4

struct ax_adc_ops {
    int (*probe)(struct ax_adc_ctrl *c);		/* once, on first use; optional */
    int (*start_channel)(struct ax_adc_ctrl *c, int channel);
    int (*start_channels)(struct ax_adc_ctrl *c, unsigned int channel_mask);

    int (*channel_data)(struct ax_adc_ctrl *c, int channel, unsigned int *data);
    int (*channels_data)(struct ax_adc_ctrl *c, unsigned int channel_mask, unsigned int *data);

    int (*stop)(struct ax_adc_ctrl *c);
};

static inline int ax_saradc_start_channel(int channel)
{ return AX_ADC_CALL(AX_ADC_SAR, start_channel, channel); }
static inline int ax_saradc_start_channels(unsigned int channel_mask)
{ return AX_ADC_CALL(AX_ADC_SAR, start_channels, channel_mask); }
static inline int ax_saradc_channel_data(int channel, unsigned int *data)
{ return AX_ADC_CALL(AX_ADC_SAR, channel_data, channel, data); }
static inline int ax_saradc_channels_data(unsigned int channel_mask, unsigned int *data)
{ return AX_ADC_CALL(AX_ADC_SAR, channels_data, channel_mask, data); }
static inline int ax_saradc_stop(void)
{ return AX_ADC_CALL(AX_ADC_SAR, stop); }

/* TSADC: channel n is the temperature sensor instance AX_ADC_TS(n) */
static inline int ax_tsadc_start_channel(int channel)
{
    if (channel < 0 || channel >= AX_TSADC_CHANNELS)
        return -AX_ADC_ERR_CHANNEL;
    return AX_ADC_CALL(AX_ADC_TS(channel), start_channel, channel);
}

static inline int ax_tsadc_channel_data(int channel, unsigned int *data)
{
    if (channel < 0 || channel >= AX_TSADC_CHANNELS)
        return -AX_ADC_ERR_CHANNEL;
    return AX_ADC_CALL(AX_ADC_TS(channel), channel_data, channel, data);
}

/* Stop every mapped sensor; unmapped ones are skipped */
static inline int ax_tsadc_stop(void)
{
    int ch, ret = 0, r;

    for (ch = 0; ch < AX_TSADC_CHANNELS; ch++) {
        r = AX_ADC_CALL(AX_ADC_TS(ch), stop);
        if (r && r != -ENODEV)
            ret = r;
    }
    return ret;
}

#endif /* __AX_ADC_H */

// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __ADC_H
#define __ADC_H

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

struct ax_adc_ops {
    int (*start_channel)(int channel);
    int (*start_channels)(unsigned int channel_mask);
    
    int (*channel_data)(int channel, unsigned int *data);
    int (*channels_data)(unsigned int channel_mask, unsigned int *data);

    int (*stop)(void);
};

extern struct ax_adc_ops saradc;

static inline int ax_saradc_start_channel(int channel) {
    if (saradc.start_channel == NULL) return -ENOSYS;

    return saradc.start_channel(channel); 
}

static inline int ax_saradc_start_channels(unsigned int channel_mask) {
    if (saradc.start_channels == NULL) return -ENOSYS;

    return saradc.start_channels(channel_mask); 
}

static inline int ax_saradc_channel_data(int channel, unsigned int *data) {  
    if (saradc.channel_data == NULL) return -ENOSYS;

    return saradc.channel_data(channel, data); 
}

static inline int ax_saradc_channels_data(unsigned int channel_mask, unsigned int *data) {  
    if (saradc.channels_data == NULL) return -ENOSYS;

    return saradc.channels_data(channel_mask, data); 
}

static inline int ax_saradc_stop(void) {
    if (saradc.stop == NULL) return -ENOSYS;

    return saradc.stop(); 
}

extern struct ax_adc_ops tsadc;

static inline int ax_tsadc_start_channel(int channel) {
    if (tsadc.start_channel == NULL) return -ENOSYS;

    return tsadc.start_channel(channel);
}

static inline int ax_tsadc_channel_data(int channel, unsigned int *data) {
    if (tsadc.channel_data == NULL) return -ENOSYS;

    return tsadc.channel_data(channel, data);
}

static inline int ax_tsadc_stop(void) {
    if (tsadc.stop == NULL) return -ENOSYS;

    return tsadc.stop();
}
#endif /* __ADC_H */

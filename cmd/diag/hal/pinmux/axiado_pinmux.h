// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Huy Nam Nguyen hnnguyen@axiado.com
 */

#ifndef __AXIADO_PINMUX_H
#define __AXIADO_PINMUX_H

#define UNUSED_PINMUX (-1)
#define REG_DEV_ID_VER_REG_ADRS_OFFSET		                        0x000
#define REG_SCRATCH_PAD_REG_N2_ADRS_OFFSET	                        0x004
#define REG_PAD_CFG_REG_0_ADRS_OFFSET		                        0x00c
#define REG_PAD_CFG_REG_1_ADRS_OFFSET		                        0x010
#define REG_PAD_CFG_REG_2_ADRS_OFFSET		                        0x014
#define REG_PAD_CFG_REG_3_ADRS_OFFSET		                        0x018
#define REG_PAD_CFG_REG_4_ADRS_OFFSET		                        0x01c
#define REG_PAD_CFG_REG_5_ADRS_OFFSET		                        0x020
#define REG_PAD_CFG_REG_6_ADRS_OFFSET		                        0x024
#define REG_PAD_CFG_REG_7_ADRS_OFFSET		                        0x028
#define REG_PAD_CFG_REG_8_ADRS_OFFSET		                        0x02c
#define REG_PAD_CFG_REG_9_ADRS_OFFSET		                        0x030
#define REG_PAD_CFG_REG_10_ADRS_OFFSET		                        0x034
#define REG_PAD_CFG_REG_11_ADRS_OFFSET		                        0x038
#define REG_PAD_CFG_REG_12_ADRS_OFFSET		                        0x03c
#define REG_PAD_CFG_REG_13_ADRS_OFFSET		                        0x040
#define REG_PAD_CFG_REG_14_ADRS_OFFSET		                        0x044
#define REG_PAD_CFG_REG_15_ADRS_OFFSET		                        0x048
#define REG_PAD_CFG_REG_16_ADRS_OFFSET		                        0x04c
#define REG_PAD_CFG_REG_17_ADRS_OFFSET		                        0x050
#define REG_PAD_CFG_REG_18_ADRS_OFFSET		                        0x054
#define REG_PAD_CFG_REG_19_ADRS_OFFSET		                        0x058
#define REG_PAD_CFG_REG_20_ADRS_OFFSET		                        0x05c
#define REG_PAD_CFG_REG_21_ADRS_OFFSET		                        0x060
#define REG_PAD_CFG_REG_22_ADRS_OFFSET		                        0x064
#define REG_PAD_CFG_REG_23_ADRS_OFFSET		                        0x068
#define REG_PAD_CFG_REG_24_ADRS_OFFSET		                        0x06c
#define REG_PAD_CFG_REG_25_ADRS_OFFSET		                        0x070
#define REG_PAD_CFG_REG_26_ADRS_OFFSET		                        0x074
#define REG_PAD_CFG_REG_27_ADRS_OFFSET		                        0x078
#define REG_PAD_CFG_REG_28_ADRS_OFFSET		                        0x07c
#define REG_PAD_CFG_REG_29_ADRS_OFFSET		                        0x080
#define REG_PAD_CFG_REG_30_ADRS_OFFSET		                        0x084
#define REG_PAD_CFG_REG_31_ADRS_OFFSET		                        0x088
#define REG_PAD_CFG_REG_32_ADRS_OFFSET		                        0x08c
#define REG_PAD_CFG_REG_33_ADRS_OFFSET		                        0x090
#define REG_PAD_CFG_REG_34_ADRS_OFFSET		                        0x094
#define REG_PAD_CFG_REG_35_ADRS_OFFSET		                        0x098
#define REG_PAD_CFG_REG_36_ADRS_OFFSET		                        0x09c
#define REG_PAD_CFG_REG_37_ADRS_OFFSET		                        0x0a0
#define REG_PAD_CFG_REG_38_ADRS_OFFSET		                        0x0a4
#define REG_PAD_CFG_REG_39_ADRS_OFFSET		                        0x0a8
#define REG_PAD_CFG_REG_40_ADRS_OFFSET		                        0x0ac
#define REG_PAD_CFG_REG_41_ADRS_OFFSET		                        0x0b0
#define REG_PAD_CFG_REG_42_ADRS_OFFSET		                        0x0b4
#define REG_PAD_CFG_REG_43_ADRS_OFFSET		                        0x0b8
#define REG_PAD_CFG_REG_44_ADRS_OFFSET		                        0x0bc
#define REG_PAD_CFG_REG_45_ADRS_OFFSET		                        0x0c0
#define REG_PAD_CFG_REG_46_ADRS_OFFSET		                        0x0c4
#define REG_PAD_CFG_REG_47_ADRS_OFFSET		                        0x0c8
#define REG_PAD_BANK_VOLTAGE_SEL_ADRS_OFFSET		                0x0cc
#define REG_I2C0_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0d0
#define REG_I2C1_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0d4
#define REG_I2C2_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0d8
#define REG_I2C3_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0dc
#define REG_I2C4_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0e0
#define REG_I2C5_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0e4
#define REG_I2C6_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0e8
#define REG_I2C7_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0ec
#define REG_I2C8_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0f0
#define REG_I2C9_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0f4
#define REG_I2C10_SLAVE_MODE_CTRL_REG_ADRS_OFFSET				    0x0f8
#define REG_I2C11_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x0fc
#define REG_I2C12_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x100
#define REG_I2C13_SLAVE_MODE_CTRL_REG_ADRS_OFFSET					0x104
#define REG_I2C_SPI_SELECT_REG_ADRS_OFFSET				            0x108
#define REG_GPIO_0_LTPI_SELECT_REG_ADRS_OFFSET					    0x10c
#define REG_GPIO_1_LTPI_SELECT_REG_ADRS_OFFSET					    0x110
#define REG_I2C_LTPI_SELECT_REG_ADRS_OFFSET				            0x114
#define REG_UART_LTPI_SELECT_REG_ADRS_OFFSET				        0x118
#define REG_SOCKET_TPM_SELECT_REG_ADRS_OFFSET				        0x11c
#define REG_SDVT_ESPI_ENABLE_REG_ADRS_OFFSET				        0x120
#define REG_I3C0_PS_CONFIG_1_REG_ADRS_OFFSET		                0x124
#define REG_I3C0_PS_CONFIG_2_REG_ADRS_OFFSET						0x128
#define REG_I3C0_PS_CONFIG_3_REG_ADRS_OFFSET					    0x12c
#define REG_I3C0_PS_CONFIG_4_REG_ADRS_OFFSET					    0x130
#define REG_I3C1_PS_CONFIG_1_REG_ADRS_OFFSET		                0x134
#define REG_I3C1_PS_CONFIG_2_REG_ADRS_OFFSET						0x138
#define REG_I3C1_PS_CONFIG_3_REG_ADRS_OFFSET					    0x13c
#define REG_I3C1_PS_CONFIG_4_REG_ADRS_OFFSET					    0x140
#define REG_I3C2_PS_CONFIG_1_REG_ADRS_OFFSET		                0x144
#define REG_I3C2_PS_CONFIG_2_REG_ADRS_OFFSET						0x148
#define REG_I3C2_PS_CONFIG_3_REG_ADRS_OFFSET					    0x14c
#define REG_I3C2_PS_CONFIG_4_REG_ADRS_OFFSET					    0x150
#define REG_I3C3_PS_CONFIG_1_REG_ADRS_OFFSET		                0x154
#define REG_I3C3_PS_CONFIG_2_REG_ADRS_OFFSET						0x158
#define REG_I3C3_PS_CONFIG_3_REG_ADRS_OFFSET					    0x15c
#define REG_I3C3_PS_CONFIG_4_REG_ADRS_OFFSET					    0x160
#define REG_I3C4_PS_CONFIG_1_REG_ADRS_OFFSET		                0x164
#define REG_I3C4_PS_CONFIG_2_REG_ADRS_OFFSET						0x168
#define REG_I3C4_PS_CONFIG_3_REG_ADRS_OFFSET					    0x16c
#define REG_I3C4_PS_CONFIG_4_REG_ADRS_OFFSET					    0x170
#define REG_I3C5_PS_CONFIG_1_REG_ADRS_OFFSET		                0x174
#define REG_I3C5_PS_CONFIG_2_REG_ADRS_OFFSET						0x178
#define REG_I3C5_PS_CONFIG_3_REG_ADRS_OFFSET					    0x17c
#define REG_I3C5_PS_CONFIG_4_REG_ADRS_OFFSET					    0x180
#define REG_I3C6_PS_CONFIG_1_REG_ADRS_OFFSET		                0x184
#define REG_I3C6_PS_CONFIG_2_REG_ADRS_OFFSET						0x188
#define REG_I3C6_PS_CONFIG_3_REG_ADRS_OFFSET					    0x18c
#define REG_I3C6_PS_CONFIG_4_REG_ADRS_OFFSET					    0x190
#define REG_I3C7_PS_CONFIG_1_REG_ADRS_OFFSET		                0x194
#define REG_I3C7_PS_CONFIG_2_REG_ADRS_OFFSET						0x198
#define REG_I3C7_PS_CONFIG_3_REG_ADRS_OFFSET					    0x19c
#define REG_I3C7_PS_CONFIG_4_REG_ADRS_OFFSET					    0x1a0
#define REG_I3C8_PS_CONFIG_1_REG_ADRS_OFFSET		                0x1a4
#define REG_I3C8_PS_CONFIG_2_REG_ADRS_OFFSET						0x1a8
#define REG_I3C8_PS_CONFIG_3_REG_ADRS_OFFSET					    0x1ac
#define REG_I3C8_PS_CONFIG_4_REG_ADRS_OFFSET					    0x1b0
#define REG_I3C_I2C_MUX_ADRS_OFFSET		                            0x1b4
#define REG_I2C_ADRS_OFFSET					                        0x1b8

struct axiado_group_config {
    char *group_name;
    unsigned offset;
    u8 bit_vals;
    u32 ctrl_bit_mask;
    u8 pin_cnt;
    u8 pin[20];
};

#endif /* __AXIADO_PINMUX_H */

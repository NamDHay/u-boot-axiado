// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Huy Nam Nguyen hnnguyen@axiado.com
 */

#include <dm.h>
#include <asm/io.h>
#include <stdio.h>

#include "ax_diag.h"
#include "ax_gpio.h"
#include "ax_pinmux.h"

#include "axiado_pinmux.h"

#if defined(CONFIG_TARGET_MK)
/*
 * mK pin groups are not defined yet, so ax_pinmux_set_state() is a no-op for
 * every function name. The IOCTRL_SP0/1/2 banks are 2 KB each.
 */
static const struct axiado_group_config axiado_groups[] = { };
#elif defined(CONFIG_AXIADO_AX3005)
static const struct axiado_group_config axiado_groups[] = {
    /* PWM Group */
    { "PWM0",   UNUSED_PINMUX, 0, 0x0, 0x1, { 6 } },
    { "PWM1",   UNUSED_PINMUX, 0, 0x0, 0x1, { 8 } },
    { "PWM2",   UNUSED_PINMUX, 0, 0x0, 0x1, { 38 } },
    { "PWM3",   UNUSED_PINMUX, 0, 0x0, 0x1, { 40 } },
    { "PWM4",   UNUSED_PINMUX, 0, 0x0, 0x1, { 70 } },
    { "PWM5",   UNUSED_PINMUX, 0, 0x0, 0x1, { 72 } },
    { "PWM6",   UNUSED_PINMUX, 0, 0x0, 0x1, { 102 } },
    { "PWM7",   UNUSED_PINMUX, 0, 0x0, 0x1, { 104 } },
    { "PWM8",   UNUSED_PINMUX, 0, 0x0, 0x1, { 134 } },
    { "PWM9",   UNUSED_PINMUX, 0, 0x0, 0x1, { 136 } },
    { "PWM10",  UNUSED_PINMUX, 0, 0x0, 0x1, { 166 } },
    { "PWM11",  UNUSED_PINMUX, 0, 0x0, 0x1, { 168 } },
    { "PWM12",  UNUSED_PINMUX, 0, 0x0, 0x1, { 198 } },
    { "PWM13",  UNUSED_PINMUX, 0, 0x0, 0x1, { 200 } },
    { "PWM14",  UNUSED_PINMUX, 0, 0x0, 0x1, { 230 } },
    { "PWM15",  UNUSED_PINMUX, 0, 0x0, 0x1, { 232 } },

    /* TACH Group */
    { "TACH0",   UNUSED_PINMUX, 0, 0x0, 0x1, { 7 } },
    { "TACH1",   UNUSED_PINMUX, 0, 0x0, 0x1, { 9 } },
    { "TACH2",   UNUSED_PINMUX, 0, 0x0, 0x1, { 39 } },
    { "TACH3",   UNUSED_PINMUX, 0, 0x0, 0x1, { 41 } },
    { "TACH4",   UNUSED_PINMUX, 0, 0x0, 0x1, { 71 } },
    { "TACH5",   UNUSED_PINMUX, 0, 0x0, 0x1, { 73 } },
    { "TACH6",   UNUSED_PINMUX, 0, 0x0, 0x1, { 103 } },
    { "TACH7",   UNUSED_PINMUX, 0, 0x0, 0x1, { 105 } },
    { "TACH8",   UNUSED_PINMUX, 0, 0x0, 0x1, { 135 } },
    { "TACH9",   UNUSED_PINMUX, 0, 0x0, 0x1, { 137 } },
    { "TACH10",  UNUSED_PINMUX, 0, 0x0, 0x1, { 167 } },
    { "TACH11",  UNUSED_PINMUX, 0, 0x0, 0x1, { 169 } },
    { "TACH12",  UNUSED_PINMUX, 0, 0x0, 0x1, { 199 } },
    { "TACH13",  UNUSED_PINMUX, 0, 0x0, 0x1, { 201 } },
    { "TACH14",  UNUSED_PINMUX, 0, 0x0, 0x1, { 231 } },
    { "TACH15",  UNUSED_PINMUX, 0, 0x0, 0x1, { 233 } },

    /* SARADC Group */
    { "SARADC0", UNUSED_PINMUX, 0, 0x0, 0x1, { 154 } },
    { "SARADC1", UNUSED_PINMUX, 0, 0x0, 0x1, { 155 } },
    { "SARADC2", UNUSED_PINMUX, 0, 0x0, 0x1, { 156 } },
    { "SARADC3", UNUSED_PINMUX, 0, 0x0, 0x1, { 157 } },
    { "SARADC4", UNUSED_PINMUX, 0, 0x0, 0x1, { 158 } },
    { "SARADC5", UNUSED_PINMUX, 0, 0x0, 0x1, { 159 } },
    { "SARADC6", UNUSED_PINMUX, 0, 0x0, 0x1, { 186 } },
    { "SARADC7", UNUSED_PINMUX, 0, 0x0, 0x1, { 187 } },
    { "SARADC8", UNUSED_PINMUX, 0, 0x0, 0x1, { 188 } },
    { "SARADC9", UNUSED_PINMUX, 0, 0x0, 0x1, { 189 } },
    { "SARADCEN",UNUSED_PINMUX, 0, 0x0, 0x1, { 190 } },

    /* I2C Group */
    { "I2C0",   UNUSED_PINMUX, 0, 0x0, 0x2, { 0, 1 } },
    { "I2C1",   UNUSED_PINMUX, 0, 0x0, 0x2, { 3, 4 } },
    { "I2C2",   UNUSED_PINMUX, 0, 0x0, 0x2, { 32, 33 } },
    { "I2C3",   UNUSED_PINMUX, 0, 0x0, 0x2, { 35, 36 } },
    { "I2C4",   REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(0), 0x2, { 64, 65 } },
    { "I2C5",   REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(1), 0x2, { 67, 68 } },
    { "I2C6",   REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(2), 0x2, { 96, 97 } },
    { "I2C7",   REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(3), 0x2, { 99, 100 } },
    { "I2C8",   REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(0), 0x2, { 128, 129 } },
    { "I2C9",   REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(1), 0x2, { 131, 132 } },
    { "I2C10",  UNUSED_PINMUX, 0, 0x0, 0x2, { 160, 161 } },
    { "I2C11",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(3), 0x2, { 163, 164 } },
    { "I2C12",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(0), 0x2, { 192, 193 } },
    { "I2C13",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(1), 0x2, { 195, 196 } },
    { "I2C14",  UNUSED_PINMUX, 0, 0x0, 0x2, { 224, 225 } },
    { "I2C15",  UNUSED_PINMUX, 0, 0x0, 0x2, { 227, 228 } },
    { "I2C17",  UNUSED_PINMUX, 0, 0x0, 0x2, { 25, 26 } },
    { "I2C18",  UNUSED_PINMUX, 0, 0x0, 0x2, { 28, 29 } },
    { "I2C19",  UNUSED_PINMUX, 0, 0x0, 0x2, { 56, 57 } },
    { "I2C20",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(0), 0x2, { 58, 59 } },
    { "I2C21",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(1), 0x2, { 61, 62 } },
    { "I2C22",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(4), 0x2, { 123, 124 } },
    { "I2C23",  REG_I2C_SPI_SELECT_REG_ADRS_OFFSET, 0, BIT(1), 0x2, { 208, 209 } },
    { "I2C24",  UNUSED_PINMUX, 0, 0x0, 0x2, { 217, 218 } },
    { "I2C25",  UNUSED_PINMUX, 0, 0x0, 0x2, { 220, 221 } },
    { "I2C26",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(2), 0x2, { 234, 235 } },
    { "I2C27",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(3), 0x2, { 237, 238 } },
    { "I2C28",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(4), 0x2, { 240, 241 } },
    { "I2C29",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(5), 0x2, { 243, 244 } },
    { "I2C30",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(6), 0x2, { 246, 247 } },
    { "I2C31",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(7), 0x2, { 249, 250 } },
    { "I2C32",  REG_I3C_I2C_MUX_ADRS_OFFSET, 0, BIT(8), 0x2, { 252, 253 } },

    /* UART Group */
    { "UART0",  UNUSED_PINMUX, 0, 0x0, 0x2, { 20, 21 } },
    { "UART1",  UNUSED_PINMUX, 0, 0x0, 0x2, { 52, 53 } },
    { "UART2",  UNUSED_PINMUX, 0, 0x0, 0x2, { 84, 85 } },
    { "UART4",  UNUSED_PINMUX, 0, 0x0, 0x2, { 94, 95 } },
    { "UART5",  UNUSED_PINMUX, 0, 0x0, 0x2, { 202, 203 } },
    { "UART6",  UNUSED_PINMUX, 0, 0x0, 0x2, { 204, 205 } },
    { "UART7",  UNUSED_PINMUX, 0, 0x0, 0x2, { 206, 207 } },
    { "UART8",  UNUSED_PINMUX, 0, 0x0, 0x2, { 54, 55 } },

    /* I3C Group */
    { "I3C4",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(0), 0x3, { 64, 65, 66 } },
    { "I3C5",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(1), 0x3, { 67, 68, 69 } },
    { "I3C6",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(2), 0x3, { 96, 97, 98 } },
    { "I3C7",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(3), 0x3, { 99, 100, 101 } },
    { "I3C8",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(0), 0x3, { 128, 129, 130 } },
    { "I3C9",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(1), 0x3, { 131, 132, 133 } },
    { "I3C11",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(3), 0x3, { 163, 164, 165 } },
    { "I3C12",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(0), 0x3, { 192, 193, 194 } },
    { "I3C13",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(1), 0x3, { 195, 196, 197 } },
    { "I3C20",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(0), 0x3, { 58, 59, 60 } },
    { "I3C21",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(1), 0x3, { 61, 62, 63 } },
    { "I3C22",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(4), 0x3, { 123, 124, 125 } },
    { "I3C26",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(2), 0x3, { 234, 235, 236 } },
    { "I3C27",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(3), 0x3, { 237, 238, 239 } },
    { "I3C28",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(4), 0x3, { 240, 241, 242 } },
    { "I3C29",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(5), 0x3, { 243, 244, 245 } },
    { "I3C30",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(6), 0x3, { 246, 247, 248 } },
    { "I3C31",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(7), 0x3, { 249, 250, 251 } },
    { "I3C32",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(8), 0x3, { 252, 253, 254 } },

    /* SPI Group */
    { "SPI0",   UNUSED_PINMUX, 0, 0x0, 0x8, { 10, 11, 12, 13, 15, 16, 17, 18 } },
    { "SPI1",   REG_SOCKET_TPM_SELECT_REG_ADRS_OFFSET, 0, BIT(1), 0x8, { 42, 43, 44, 45, 47, 48, 49 ,50 } },
    { "SPI2",   UNUSED_PINMUX, 0, 0x0, 0x7, { 142, 143, 144, 145, 148, 149 } },
    { "SPI3",   UNUSED_PINMUX, 0, 0x0, 0x7, { 106, 107, 108, 109, 111, 112, 113 } },
    { "SPI5",   REG_I2C_SPI_SELECT_REG_ADRS_OFFSET, 1, BIT(1), 16, { 10, 11, 12, 13, 15, 16, 17, 18, 60, 61, 62, 63, 57, 58, 59 } },
    { "SPI6",   REG_I2C_SPI_SELECT_REG_ADRS_OFFSET, 1, BIT(2), 0x7, { 239, 240, 241, 242, 235, 236, 237 } },

    /* eSPI Group */
    { "ESPI0",  UNUSED_PINMUX, 0, 0x0, 0x8, { 74, 75, 76, 77, 78, 79, 80, 83 } },

    /* RMII Group */
    { "RMII0",  UNUSED_PINMUX, 0, 0x0, 0x7, { 87, 88, 89, 90, 91, 92, 93 } },
    { "RMII1",  UNUSED_PINMUX, 0, 0x0, 0x7, { 116, 117, 118, 119, 120, 121, 122 } },

    /* TPM Group */
    { "TPM0",   REG_SOCKET_TPM_SELECT_REG_ADRS_OFFSET, 1, BIT(1), 0x7, { 42, 43, 44, 45, 47, 48, 49 } },
    { "TPM1",   REG_SOCKET_TPM_SELECT_REG_ADRS_OFFSET, 1, BIT(1), 0x7, { 239, 240, 241, 242, 235, 236, 237 } },

    /* SGPIO Group */
    { "SGPIO0", UNUSED_PINMUX, 0, 0x0, 0x4, { 138, 139, 140, 141 } },
    { "SGPIO1", UNUSED_PINMUX, 0, 0x0, 0x4, { 170, 171, 172, 173 } },
};
#elif CONFIG_AXIADO_AX3000
static const struct axiado_group_config axiado_groups[] = {
    /* PWM Group */
    { "PWM0",   UNUSED_PINMUX, 0, 0x0, 0x1, { 6 } },
    { "PWM1",   UNUSED_PINMUX, 0, 0x0, 0x1, { 8 } },
    { "PWM2",   UNUSED_PINMUX, 0, 0x0, 0x1, { 38 } },
    { "PWM3",   UNUSED_PINMUX, 0, 0x0, 0x1, { 40 } },
    { "PWM4",   UNUSED_PINMUX, 0, 0x0, 0x1, { 70 } },
    { "PWM5",   UNUSED_PINMUX, 0, 0x0, 0x1, { 72 } },
    { "PWM6",   UNUSED_PINMUX, 0, 0x0, 0x1, { 102 } },
    { "PWM7",   UNUSED_PINMUX, 0, 0x0, 0x1, { 104 } },
    { "PWM8",   UNUSED_PINMUX, 0, 0x0, 0x1, { 134 } },
    { "PWM9",   UNUSED_PINMUX, 0, 0x0, 0x1, { 136 } },
    { "PWM10",  UNUSED_PINMUX, 0, 0x0, 0x1, { 166 } },
    { "PWM11",  UNUSED_PINMUX, 0, 0x0, 0x1, { 168 } },
    { "PWM12",  UNUSED_PINMUX, 0, 0x0, 0x1, { 198 } },
    { "PWM13",  UNUSED_PINMUX, 0, 0x0, 0x1, { 200 } },
    { "PWM14",  UNUSED_PINMUX, 0, 0x0, 0x1, { 230 } },
    { "PWM15",  UNUSED_PINMUX, 0, 0x0, 0x1, { 232 } },

    /* TACH Group */
    { "TACH0",   UNUSED_PINMUX, 0, 0x0, 0x1, { 7 } },
    { "TACH1",   UNUSED_PINMUX, 0, 0x0, 0x1, { 9 } },
    { "TACH2",   UNUSED_PINMUX, 0, 0x0, 0x1, { 39 } },
    { "TACH3",   UNUSED_PINMUX, 0, 0x0, 0x1, { 41 } },
    { "TACH4",   UNUSED_PINMUX, 0, 0x0, 0x1, { 71 } },
    { "TACH5",   UNUSED_PINMUX, 0, 0x0, 0x1, { 73 } },
    { "TACH6",   UNUSED_PINMUX, 0, 0x0, 0x1, { 103 } },
    { "TACH7",   UNUSED_PINMUX, 0, 0x0, 0x1, { 105 } },
    { "TACH8",   UNUSED_PINMUX, 0, 0x0, 0x1, { 135 } },
    { "TACH9",   UNUSED_PINMUX, 0, 0x0, 0x1, { 137 } },
    { "TACH10",  UNUSED_PINMUX, 0, 0x0, 0x1, { 167 } },
    { "TACH11",  UNUSED_PINMUX, 0, 0x0, 0x1, { 169 } },
    { "TACH12",  UNUSED_PINMUX, 0, 0x0, 0x1, { 199 } },
    { "TACH13",  UNUSED_PINMUX, 0, 0x0, 0x1, { 201 } },
    { "TACH14",  UNUSED_PINMUX, 0, 0x0, 0x1, { 231 } },
    { "TACH15",  UNUSED_PINMUX, 0, 0x0, 0x1, { 233 } },

    /* SARADC Group */
    { "SARADC0", UNUSED_PINMUX, 0, 0x0, 0x1, { 154 } },
    { "SARADC1", UNUSED_PINMUX, 0, 0x0, 0x1, { 155 } },
    { "SARADC2", UNUSED_PINMUX, 0, 0x0, 0x1, { 156 } },
    { "SARADC3", UNUSED_PINMUX, 0, 0x0, 0x1, { 157 } },
    { "SARADC4", UNUSED_PINMUX, 0, 0x0, 0x1, { 158 } },
    { "SARADC5", UNUSED_PINMUX, 0, 0x0, 0x1, { 159 } },
    { "SARADC6", UNUSED_PINMUX, 0, 0x0, 0x1, { 186 } },
    { "SARADC7", UNUSED_PINMUX, 0, 0x0, 0x1, { 187 } },
    { "SARADC8", UNUSED_PINMUX, 0, 0x0, 0x1, { 188 } },
    { "SARADC9", UNUSED_PINMUX, 0, 0x0, 0x1, { 189 } },
    { "SARADCEN",UNUSED_PINMUX, 0, 0x0, 0x1, { 190 } },

    /* I2C Group */
    { "I2C0",   UNUSED_PINMUX, 0, 0x0, 3, { 0, 1, 2 } },
    { "I2C1",   UNUSED_PINMUX, 0, 0x0, 3, { 3, 4, 5} },
    { "I2C2",   UNUSED_PINMUX, 0, 0x0, 2, { 32, 33 } },
    { "I2C3",   UNUSED_PINMUX, 0, 0x0, 2, { 35, 36 } },
    { "I2C4",   UNUSED_PINMUX, 0, 0x0, 2, { 64, 65 } },
    { "I2C5",   UNUSED_PINMUX, 0, 0x0, 2, { 67, 68 } },
    { "I2C6",   UNUSED_PINMUX, 0, 0x0, 2, { 96, 97 } },
    { "I2C7",   UNUSED_PINMUX, 0, 0x0, 2, { 99, 100 } },
    { "I2C8",   UNUSED_PINMUX, 0, 0x0, 2, { 128, 129 } },
    { "I2C9",   UNUSED_PINMUX, 0, 0x0, 2, { 131, 132 } },
    { "I2C10",  UNUSED_PINMUX, 0, 0x0, 3, { 160, 161, 162 } },
    { "I2C11",  UNUSED_PINMUX, 0, 0x0, 3, { 163, 164, 165 } },
    { "I2C12",  UNUSED_PINMUX, 0, 0x0, 3, { 192, 193, 194 } },
    { "I2C13",  UNUSED_PINMUX, 0, 0x0, 3, { 195, 196, 197 } },
    { "I2C14",  UNUSED_PINMUX, 0, 0x0, 3, { 224, 225, 226 } },
    { "I2C15",  UNUSED_PINMUX, 0, 0x0, 3, { 227, 228, 229 } },

    /* UART Group */
    { "UART0",  UNUSED_PINMUX, 0, 0x0, 2, { 20, 21 } },
    { "UART1",  UNUSED_PINMUX, 0, 0x0, 2, { 52, 53 } },
    { "UART2",  UNUSED_PINMUX, 0, 0x0, 2, { 84, 85 } },
    { "UART4",  UNUSED_PINMUX, 0, 0x0, 2, { 94, 95 } },
    { "UART5",  UNUSED_PINMUX, 0, 0x0, 2, { 202, 203 } },
    { "UART6",  UNUSED_PINMUX, 0, 0x0, 2, { 204, 205 } },
    { "UART7",  UNUSED_PINMUX, 0, 0x0, 2, { 206, 207 } },
    { "UART8",  UNUSED_PINMUX, 0, 0x0, 2, { 54, 55 } },

    /* I3C Group */
    { "I3C6",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(2), 3, { 96, 97, 98 } },
    { "I3C7",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(3), 3, { 99, 100, 101 } },
    { "I3C8",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(0), 3, { 128, 129, 130 } },
    { "I3C9",   REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(1), 3, { 131, 132, 133 } },
    { "I3C12",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(0), 3, { 192, 193, 194 } },
    { "I3C13",  REG_I3C_I2C_MUX_ADRS_OFFSET, 1, BIT(1), 3, { 195, 196, 197 } },

    /* SPI Group */
    { "SPI0",   UNUSED_PINMUX, 0, 0x0, 9, { 10, 11, 12, 13, 14, 15, 16, 17, 18 } },
    { "SPI1",   UNUSED_PINMUX, 0, 0x0, 10, { 42, 43, 44, 45, 46, 47, 48, 49 ,50, 51 } },
    { "SPI3",   UNUSED_PINMUX, 0, 0x0, 7, { 106, 107, 108, 109, 111, 112, 113 } },

    /* eSPI Group */
    { "ESPI0",  UNUSED_PINMUX, 0, 0x0, 9, { 19, 74, 75, 76, 77, 78, 79, 80, 83 } },

    /* RMII Group */
    { "RMII0",  UNUSED_PINMUX, 0, 0x0, 7, { 87, 88, 89, 90, 91, 92, 93 } },
    { "RMII1",  UNUSED_PINMUX, 0, 0x0, 7, { 116, 117, 118, 119, 120, 121, 122 } },


    /* SGPIO Group */
    { "SGPIO0", UNUSED_PINMUX, 0, 0x0, 16, { 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153 } },
    { "SGPIO1", UNUSED_PINMUX, 0, 0x0, 16, { 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185 } },

    /* I2S Group */
    { "I2S", UNUSED_PINMUX, 0, 0x0, 0x3, { 22, 23, 24 } },
};
#endif

static void __iomem *axiado_pinmux_get_base(int selector) {
    u8 first_pin = axiado_groups[selector].pin[0];
#if defined(CONFIG_TARGET_MK)
    /* unreachable until mK groups are added: 64 pins per IOCTRL bank is a guess */
    if (first_pin < 64)
        return (void __iomem *)AX3000_CSR_BASE_ADRS_IOCTRL_SP0;
    else if (first_pin < 128)
        return (void __iomem *)AX3000_CSR_BASE_ADRS_IOCTRL_SP1;
    else
        return (void __iomem *)AX3000_CSR_BASE_ADRS_IOCTRL_SP2;
#else
    if (first_pin < 64)
        return (void __iomem *)AX3000_CSR_BASE_ADRS_IOCTL_0;
    else if (first_pin < 128)
        return (void __iomem *)AX3000_CSR_BASE_ADRS_IOCTL_1;
    else if (first_pin < 192)
        return (void __iomem *)AX3000_CSR_BASE_ADRS_IOCTL_2;
    else
        return (void __iomem *)AX3000_CSR_BASE_ADRS_IOCTL_3;
#endif
}

static int axiado_pinmux_set_state(const char* function) {
    int i;
    int selector;
    int pin_count;
    void __iomem *base;

    for (selector = 0;
            selector < ARRAY_SIZE(axiado_groups);
            selector++) {
        if (!strcmp(function,
                    axiado_groups[selector].group_name)) {
            break;
        }
    }
    printf("%s: function=%s\n", __func__, function);

    if (selector >= ARRAY_SIZE(axiado_groups))
        return 0;

    pin_count = axiado_groups[selector].pin_cnt;
    printf("%s: Request bypass mode for %d pin: ", __func__, pin_count);
    for (i = 0; i < pin_count; i++) {
        ax_gpio_request(axiado_groups[selector].pin[i], "bypass");
        printf("%d ", axiado_groups[selector].pin[i]);
    }
    printf("\n");

    if (axiado_groups[selector].offset == UNUSED_PINMUX)
        return 0;
    base = axiado_pinmux_get_base(selector);
    if (axiado_groups[selector].bit_vals)
        setbits_le32(base + axiado_groups[selector].offset, axiado_groups[selector].ctrl_bit_mask);           
    else
        clrbits_le32(base + axiado_groups[selector].offset, axiado_groups[selector].ctrl_bit_mask);           

    return 0;
}

struct ax_pinmux_ops pinmux = {
    .set_state = axiado_pinmux_set_state,
};

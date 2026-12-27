// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Diag test table for the scm3005 board. Bus numbers, GPIO pins, addresses and
 * ports below are board data; edit them here, not in diag_common.c.
 */

#include "ax_diag.h"
#include <linux/kernel.h>

struct diag_test diag_list[] = {
#ifdef CONFIG_CMD_AX_MEM
    {
        "mem",
        "mem diagnostic test",
        .test = {
            { "ax_memtest 0x90000000 0x100000 1", 10000, 0 }
        }
    },
#endif

#ifdef CONFIG_CMD_AX_GPIO
    {
        "gpio",
        "gpio diagnostic test",
        .test = {
            { "ax_gpio set 6", 100, 0 },
            { "ax_gpio set 30", 100, 0 },
            { "ax_gpio set 31", 100, 0 },
            { "ax_gpio set 126", 100, 0 },
        }
    },
#endif

#ifdef CONFIG_CMD_AX_SARADC
    {
        "saradc",
        "saradc diagnostic test",
        .test = {
            { "ax_saradc single 0 0 10000", 500, 0 },
            { "ax_saradc single 1 0 10000", 500, 0 },
            { "ax_saradc single 2 0 10000", 500, 0 },
            { "ax_saradc single 3 0 10000", 500, 0 },
            { "ax_saradc single 4 0 10000", 500, 0 },
            { "ax_saradc single 5 0 10000", 500, 0 },
            { "ax_saradc single 6 0 10000", 500, 0 },
            { "ax_saradc single 7 0 10000", 500, 0 },
        },
    },
#endif

#ifdef CONFIG_CMD_AX_TSADC
    {
        "tsadc",
        "tsadc diagnostic test",
        .test = {
            { "ax_tsadc single 0 1852 2776", 500, 0 },
            { "ax_tsadc single 1 1852 2776", 500, 0 },
            { "ax_tsadc single 2 1852 2776", 500, 0 },
            { "ax_tsadc single 3 1852 2776", 500, 0 },
        },
    },
#endif

#ifdef CONFIG_CMD_AX_EMMC
    {
        "emmc",
        "emmc diagnostic test",
        .test = {
            { "ax_mmc init 2 2 2; ax_mmc memtest 0 100", 5000, 0 },
        },
    },
#endif

#ifdef CONFIG_CMD_AX_HDMI
    {
        "hdmi",
        "hdmi diagnostic test",
        .test = {
            { "ax_hdmi bist", 5000, 0 },
        }
    },
#endif

#ifdef CONFIG_CMD_AX_I2C
    {
        "i2c",
        "i2c diagnostic test",
        .test = {
#ifdef CONFIG_CMD_AX_VSENS
            { "ax_ina read i2c 16 0x41", 5000, 0 },
            { "ax_ina read i2c 16 0x42", 5000, 0 },
            { "ax_ina read i2c 16 0x43", 5000, 0 },
            { "ax_ina read i2c 16 0x48", 5000, 0 },
            { "ax_ina read i2c 16 0x49", 5000, 0 },
            { "ax_ina read i2c 16 0x4a", 5000, 0 },
            { "ax_ina read i2c 16 0x4b", 5000, 0 },
            { "ax_ina read i2c 16 0x4c", 5000, 0 },
#endif
#ifdef CONFIG_CMD_AX_TSENS
            { "ax_temp read i2c 16 0x4e", 5000, 0 },
            { "ax_temp read i2c 16 0x4f", 5000, 0 },
#endif
#ifdef CONFIG_CMD_AX_EEPROM
            { "ax_eeprom memtest i2c 16 0x50 0 100", 5000, 0 },
#endif
        }
    },
#endif

#ifdef CONFIG_CMD_AX_I3C
    {
        "i3c",
        "i3c diagnostic test",
        .test = {
#ifdef CONFIG_CMD_AX_VSENS
            /* { "ax_ina read i3c 16 0x41", 5000, 0 }, */
            /* { "ax_ina read i3c 16 0x42", 5000, 0 }, */
            /* { "ax_ina read i3c 16 0x43", 5000, 0 }, */
            /* { "ax_ina read i3c 16 0x48", 5000, 0 }, */
            /* { "ax_ina read i3c 16 0x49", 5000, 0 }, */
            /* { "ax_ina read i3c 16 0x4a", 5000, 0 }, */
            /* { "ax_ina read i3c 16 0x4b", 5000, 0 }, */
            /* { "ax_ina read i3c 16 0x4c", 5000, 0 }, */
#endif
#ifdef CONFIG_CMD_AX_TSENS
            /* { "ax_temp read i3c 16 0x4e", 5000, 0 }, */
            /* { "ax_temp read i3c 16 0x4f", 5000, 0 }, */
#endif
#ifdef CONFIG_CMD_AX_EEPROM
            /* { "ax_eeprom memtest i3c 16 0x50 0 100", 5000, 0 }, */
#endif
        }
    },
#endif

#ifdef CONFIG_CMD_AX_LTPI
    {
        "ltpi",
        "ltpi diagnostic test",
        .test = {
            /* Skipped: RX PLL needs a clock from the link partner, see hal/ISSUE.txt */
            /* { "ax_ltpi init; ax_ltpi set gpio 0 1; ax_ltpi get gpio 0", 10000, 0 }, */
        }
    },
#endif

#ifdef CONFIG_CMD_AX_UART
    {
        "uart",
        "uart diagnostic test",
        .test = {
            { "ax_uart ext_lb 0", 1000, 0 },
            { "ax_uart ext_lb 1", 1000, 0 },
            { "ax_uart ext_lb 2", 1000, 0 },
            { "ax_uart ext_lb 4", 1000, 0 },
            { "ax_uart ext_lb 5", 1000, 0 },
            { "ax_uart ext_lb 6", 1000, 0 },
            { "ax_uart ext_lb 7", 1000, 0 },
        }
    },
#endif

#ifdef CONFIG_CMD_AX_PCIE
    {
        "pcie",
        "pcie diagnostic test",
        .test = {
            /*
             * Checks run from the root port (port 2, x2) against the endpoint
             * on bus 1 (port 1, x1: Axiado vendor 0x1e6b, device ID = lanes = 1,
             * Trusted Services class 0x0b8000).
             */
            { "ax_gpio input 34; ax_pcie_ep init 1 4", 10000, 0 },
            { "ax_gpio clear 203; ax_gpio input 37; ax_pcie init 2 4; "
              "ax_pcie bar_test 2 1.0.0, 0x100; "
              "ax_pcie id_check 2 1.0.0 1e6b 1; "
              "ax_pcie id_check 2 1.0.0 1e6b 1 0b8000; "
              "ax_pcie link_check 2 1.0.0 4 1; "
              "ax_pcie aer 2 1.0.0; "
              , 150000, 0 },

#ifdef CONFIG_CMD_AX_NVME
            /* { "ax_nvme init 1; ax_nvme compare 0 100", 10000, 0 }, */
            /* { "ax_nvme init 2; ax_nvme compare 0 100", 10000, 0 }, */
#endif
        }
    },
#endif

#ifdef CONFIG_CMD_AX_RTC
    {
        "rtc",
        "rtc diagnostic test",
        .test = {
            { "ax_rtc test 15 1", 20000, 0 },
        }
    },
#endif

#ifdef CONFIG_CMD_AX_NET
    {
        "net",
        "ethernet diagnostic test",
        .test = {
            { "ax_net probe", 5000, 0 },
            { "ax_net start 0 10g; ax_mii link 0 0 rxaui", 10000, 0 },
            { "ax_net start 1 1g; ax_mii link 0 1 sgmii", 10000, 0 },
            { "ax_net start 2 1g; ax_mii link 0 2 sgmii", 10000, 0 },
            { "ax_net start 3 1g; ax_mii link 0 3 sgmii", 10000, 0 },
            { "ax_net start 4 1g; ax_mii link 0 4 sgmii", 10000, 0 },
            /* external PHY loopback: 16 frames of 64 bytes sent, received and compared */
            { "ax_net start 0 10g; ax_net loopback 0 1024 100; ax_net stats 0", 30000, 0 },
            { "ax_net start 1 1g; ax_net loopback 1 1024 100; ax_net stats 1", 30000, 0 },
            { "ax_net start 2 1g; ax_net loopback 2 1024 100; ax_net stats 2", 30000, 0 },
            { "ax_net start 3 1g; ax_net loopback 3 1024 100; ax_net stats 3", 30000, 0 },
            { "ax_net start 4 1g; ax_net loopback 4 1024 100; ax_net stats 4", 30000, 0 },
            /* RMII (DP83822): only ports 1 and 2 */
            { "ax_net start 1 100m; ax_net loopback 1 1024 100; ax_net stats 1", 30000, 0 },
            { "ax_net start 2 100m; ax_net loopback 2 1024 100; ax_net stats 2", 30000, 0 },
        }
    },
#endif

#ifdef CONFIG_CMD_AX_SGPIO
    {
        "sgpio",
        "sgpio diagnostic test",
        .test = {
            { "ax_sgpio request 0 512; ax_sgpio request 1 512; ax_sgpio ext_lb 0 1 16", 1000, 0 },
        }
    },
#endif

#ifdef CONFIG_CMD_AX_SPI
    {
        "spi",
        "spi diagnostic test",
        .test = {
#ifdef CONFIG_CMD_AX_FLASH
            { "ax_flash init 0 0; ax_flash memtest 0 0 0x1000", 5000, 0 },
            { "ax_flash init 0 1; ax_flash memtest 0 0 0x1000", 5000, 0 },
#endif
        }
    },
#endif

#ifdef CONFIG_CMD_AX_USB
    {
        "usb",
        "usb diagnostic test",
        .test = {
            { "ax_usb stop; ax_usb init port 0 hs; ax_usb info; ax_usb compare 0 0xa0000000 0 1000", 7000, 0 },
            /* { "ax_usb stop; ax_usb init port 1 hs; ax_usb info; ax_usb compare 0 0xa0000000 0 1000", 7000, 0 }, */
            /* { "ax_usb stop; ax_usb init port 2 hs; ax_usb info; ax_usb compare 0 0xa0000000 0 1000", 7000, 0 }, */
            /* { "ax_usb stop; ax_usb init port 3 hs; ax_usb info; ax_usb compare 0 0xa0000000 0 1000", 7000, 0 }, */
            { "ax_usb stop; ax_usb init port 4 hs; ax_usb info; ax_usb compare 0 0xa0000000 0 1000", 7000, 0 },
            { "ax_usb stop; ax_usb init port 5 hs; ax_usb info; ax_usb compare 0 0xa0000000 0 1000", 7000, 0 },
        }
    },
#endif

};

unsigned int diag_list_size = ARRAY_SIZE(diag_list);

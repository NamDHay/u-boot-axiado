// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <command.h>
#include <string.h>
#include <ax_adc.h>
#include <ax_emmc.h>
#include <ax_net.h>
#include <ax_gpio.h>
#include <ax_hdmi_bridge.h>
#include <ax_hdmi_lcdc.h>
#include <ax_hdmi_phy.h>
#include <ax_i2c.h>
#include <ax_i3c.h>
#include <ax_ltpi.h>
#include <ax_mailbox.h>
#include <ax_mmu.h>
#include <ax_pcie.h>
#include <ax_pwm.h>
#include <ax_rtc.h>
#include <ax_sgpio.h>
#include <ax_spi.h>
#include <ax_tpm.h>
#include <ax_uart.h>
#include <ax_wdt.h>

/* The ax_<ip>_list() functions are always linked (weak/obj-y HAL core). */
static const struct {
	const char *name;
	int (*list)(void);
} ax_ip_tbl[] = {
	{ "adc", ax_adc_list },
	{ "emmc", ax_emmc_list },
	{ "eth", ax_eth_list },
	{ "gpio", ax_gpio_list },
	{ "hdmi_bridge", ax_hdmi_bridge_list },
	{ "hdmi_lcdc", ax_hdmi_lcdc_list },
	{ "hdmi_phy", ax_hdmi_phy_list },
	{ "i2c", ax_i2c_list },
	{ "i3c", ax_i3c_list },
	{ "ltpi", ax_ltpi_list },
	{ "mbox", ax_mbox_list },
	{ "mmu", ax_mmu_list },
	{ "pcie", ax_pcie_list },
	{ "pwm", ax_pwm_list },
	{ "rtc", ax_rtc_list },
	{ "sgpio", ax_sgpio_list },
	{ "spi", ax_spi_list },
	{ "tpm", ax_tpm_list },
	{ "uart", ax_uart_list },
	{ "wdt", ax_wdt_list },
};

static int do_ax_ip_list(struct cmd_tbl *cmdtp, int flag,
			 int argc, char *const argv[])
{
	int i, found = 0;

	for (i = 0; i < ARRAY_SIZE(ax_ip_tbl); i++) {
		if (argc > 1 && strcmp(argv[1], ax_ip_tbl[i].name))
			continue;
		found = 1;
		printf("[%s]\n", ax_ip_tbl[i].name);
		ax_ip_tbl[i].list();
	}

	if (!found) {
		printf("Unknown IP '%s'\n", argv[1]);
		return CMD_RET_FAILURE;
	}

	return CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_ip,
	"list [ip] - list the instances of every IP (or only <ip>), e.g. i2c, gpio, uart\n");

U_BOOT_CMD_WITH_SUBCMDS(ax_ip, "Axiado IP instance list", ax_ip_help_text,
	U_BOOT_SUBCMD_MKENT(list, 2, 1, do_ax_ip_list));

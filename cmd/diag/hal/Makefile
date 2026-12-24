# SoC instance maps (data only): base/<soc>/<ip>_map.c. mK also sets AX3005, so it is last.
diag-soc-$(CONFIG_AXIADO_AX3000) := A0
diag-soc-$(CONFIG_AXIADO_AX3005) := Ultra
diag-soc-$(CONFIG_TARGET_MK)     := mK

ccflags-$(CONFIG_CMD_AX_DIAG) += \
	$(addprefix -I,$(shell find $(srctree)/cmd/diag \( -name eip_linux -o -name eip_sample \) -prune -o -type d -print))

obj-y						+= adc/ax_adc.o base/$(diag-soc-y)/adc_map.o
obj-$(CONFIG_INNO_SARADC)	+= adc/inno_saradc.o
obj-$(CONFIG_INNO_TSADC)	+= adc/inno_tsadc.o

# obj-y						+= can/ax_can.o

obj-$(CONFIG_CMD_AX_EEPROM)	+= eeprom/ax_eeprom.o

obj-y						+= emmc/ax_emmc.o base/$(diag-soc-y)/emmc_map.o
obj-$(CONFIG_ARASAN_SDHCI) 	+= emmc/arasan_sdhci.o emmc/arasan_sdhci_hs.o

obj-y						+= ethernet/ax_net.o base/$(diag-soc-y)/eth_map.o
obj-$(CONFIG_AXIADO_HCP_ETH)	+= ethernet/axiado/axiado_hcp.o \
								   ethernet/axiado/shim/shim_platform.o \
								   ethernet/axiado/shim/mac_config.o \
								   ethernet/axiado/shim/shim_eip_config.o \
								   ethernet/axiado/shim/phy_mdio.o \
								   ethernet/axiado/shim/phy_interrupt.o
obj-$(CONFIG_AXIADO_HCP_DATAPATH_EIP) += ethernet/axiado/eip197/eip_dev.o \
								   ethernet/axiado/eip197/eip_hw.o \
								   ethernet/axiado/eip197/eip_fw.o \
								   ethernet/axiado/eip197/eip_ring.o \
								   ethernet/axiado/eip197/eip_197_global_firmware.o
obj-$(CONFIG_AXIADO_HCP_EIP_IRQ) += ethernet/axiado/eip197/eip_irq.o
obj-$(CONFIG_DWC_EQOS_ETH)	+= ethernet/dwc/dwc_eqos.o

obj-y						+= mdio/ax_mdio.o mdio/ax_phy.o mdio/marvel.o mdio/marvel10g.o mdio/realtek.o mdio/dp83822.o

obj-y						+= gpio/ax_gpio.o base/$(diag-soc-y)/gpio_map.o
obj-$(CONFIG_CDNS_GPIO) 	+= gpio/cdns_gpio.o

obj-y						+= hdmi/axiado/axiado_drm.o hdmi/ax_hdmi_lcdc.o hdmi/ax_hdmi_phy.o hdmi/ax_hdmi_bridge.o \
	base/$(diag-soc-y)/hdmi_lcdc_map.o base/$(diag-soc-y)/hdmi_phy_map.o base/$(diag-soc-y)/hdmi_bridge_map.o
obj-$(CONFIG_INNO_HDMI) 	+= hdmi/axiado/inno_hdmi.o
obj-$(CONFIG_ANX7688) 		+= hdmi/bridge/anx7688.o

obj-y 						+= i2c/ax_i2c.o base/$(diag-soc-y)/i2c_map.o
obj-$(CONFIG_CDNS_I2C) 		+= i2c/cdns_i2c.o

obj-y 						+= i3c/ax_i3c.o base/$(diag-soc-y)/i3c_map.o
obj-$(CONFIG_CDNS_I3C) 		+= i3c/cdns_i3c.o

obj-$(CONFIG_AXIADO_JTAG) 	+= jtag/axiado_jtag.o

# the jtag HAL is not ported to mK (HOST_JTAG0/1 replace the DSUB JTAG-AP)
ifneq ($(CONFIG_TARGET_MK),y)
	obj-y 						+= jtag/axiado_jtag.o
endif
obj-y						+= ltpi/ax_ltpi.o base/$(diag-soc-y)/ltpi_map.o
obj-$(CONFIG_AXIADO_LTPI) 	+= ltpi/axiado_ltpi.o

obj-y						+= mailbox/ax_mailbox.o base/$(diag-soc-y)/mbox_map.o
obj-$(CONFIG_AXIADO_MBOX) 	+= mailbox/axiado_mailbox.o

obj-y						+= mmu/ax_mmu.o base/$(diag-soc-y)/mmu_map.o
obj-$(CONFIG_AXIADO_MMU) 	+= mmu/axiado_mmu.o
obj-y 						+= mdio/ax_mdio.o

obj-$(CONFIG_CMD_AX_PCIE) 	+= pcie/ax_pcie.o
obj-y += pcie/ax_pcie_core.o base/$(diag-soc-y)/pcie_map.o
# ax_xhci_pci.o calls the pcie ops, so keep the weak stub when only xHCI is built
obj-$(CONFIG_AXIADO_XHCI) 	+= pcie/ax_pcie.o
obj-$(CONFIG_RAMBUS_PCIE) 	+= pcie/axiado_pcie.o pcie/axiado_pcie_ep.o

obj-$(CONFIG_CMD_AX_NVME) 	+= nvme/ax_nvme.o

obj-y						+= pinmux/ax_pinmux.o
obj-$(CONFIG_AXIADO_PINMUX) += pinmux/axiado_pinmux.o

obj-y						+= pwm/ax_pwm.o base/$(diag-soc-y)/pwm_map.o
obj-$(CONFIG_CDNS_PWM) 		+= pwm/cdns_pwm.o

obj-y						+= rtc/ax_rtc.o base/$(diag-soc-y)/rtc_map.o
obj-$(CONFIG_CDNS_RTC) 		+= rtc/cdns_rtc.o

obj-y						+= sgpio/ax_sgpio.o base/$(diag-soc-y)/sgpio_map.o
obj-$(CONFIG_AXIADO_SGPIO) 	+= sgpio/axiado_sgpio.o

obj-y 						+= spi/ax_spi.o base/$(diag-soc-y)/spi_map.o
obj-$(CONFIG_DWC_SPI) 		+= spi/dwc_spi.o
obj-$(CONFIG_CMD_AX_FLASH) 	+= flash/ax_flash.o

obj-y						+= tpm/ax_tpm.o base/$(diag-soc-y)/tpm_map.o
obj-$(CONFIG_OPENTITAN_TPM)	+= tpm/opentitan_tpm.o

obj-y						+= uart/ax_uart.o base/$(diag-soc-y)/uart_map.o
obj-$(CONFIG_CDNS_UART) 	+= uart/cdns_uart.o

obj-$(CONFIG_AXIADO_XHCI) 	+= usb/host/ax_xhci_pci.o usb/host/ax_usb.o usb/host/xhci.o usb/host/xhci_ring.o usb/host/xhci_msc.o usb/host/xhci_hw.o base/$(diag-soc-y)/usb_host_map.o

obj-$(CONFIG_CRG_XHCI) 		+= usb/gadget/crg_udc.o usb/gadget/ax_usb_dev.o base/$(diag-soc-y)/usb_dev_map.o

obj-y 						+= wdt/ax_wdt.o base/$(diag-soc-y)/wdt_map.o
obj-$(CONFIG_CDNS_WDT) 		+= wdt/cdns_wdt.o
obj-$(CONFIG_AXIADO_WDT) 	+= wdt/axiado_wdt.o

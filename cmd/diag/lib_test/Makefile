ccflags-$(CONFIG_CMD_AX_DIAG) += \
	$(addprefix -I,$(shell find $(srctree)/cmd/diag \( -name eip_linux -o -name eip_sample \) -prune -o -type d -print))

obj-$(CONFIG_CMD_AX_SARADC) += adc/saradc_cli.o

obj-$(CONFIG_CMD_AX_TSADC) 	+= adc/tsadc_cli.o

obj-$(CONFIG_CMD_AX_EMMC) 	+= emmc/emmc_cli.o

# eth_cli.o needs the old HCP API (hcp_main.h, eth_net, eip197): off until ported to axiado_hcp
# obj-$(CONFIG_CMD_AX_ETH) 	+= eth/eth_cli.o

obj-$(CONFIG_CMD_AX_GPIO) 	+= gpio/gpio_cli.o

obj-$(CONFIG_CMD_AX_HDMI) 	+= hdmi/hdmi_cli.o

obj-$(CONFIG_CMD_AX_IP) 	+= ip/ip_cli.o
obj-$(CONFIG_CMD_AX_NET) 	+= net/net_cli.o
obj-$(CONFIG_AX_NET_LWIP) 	+= net/
obj-$(CONFIG_CMD_AX_MDIO) 	+= mdio/mdio_cli.o
obj-$(CONFIG_CMD_AX_I2C) 	+= i2c/i2c_cli.o
obj-$(CONFIG_CMD_AX_I3C) 	+= i3c/i3c_cli.o

obj-$(CONFIG_CMD_AX_EEPROM) += eeprom/eeprom_cli.o
obj-$(CONFIG_CMD_AX_TSENS) 	+= temp_sensor/tmp_cli.o
obj-$(CONFIG_CMD_AX_VSENS) 	+= ina_sensor/ina_cli.o
obj-$(CONFIG_CMD_AX_MPM) 	+= mpm/mpm_cli.o

obj-$(CONFIG_CMD_AX_JTAG) 	+= jtag/jtag_cli.o jtag/jtag_dap.o jtag/m0.o \
				   jtag/armv8_dbg.o jtag/r52.o jtag/a53.o \
				   jtag/a35.o

obj-$(CONFIG_CMD_AX_LTPI) 	+= ltpi/ltpi_cli.o

obj-$(CONFIG_CMD_AX_MBX) 	+= mailbox/mbox_cli.o

obj-$(CONFIG_CMD_AX_MEM) 	+= mem/mem_cli.o

obj-$(CONFIG_CMD_AX_MMU) 	+= mmu/mmu_cli.o

obj-$(CONFIG_CMD_AX_PCIE) 	+= pcie/pcie_cli.o
obj-$(CONFIG_CMD_AX_NVME) 	+= nvme/nvme_cli.o
obj-$(CONFIG_CMD_AX_E1000) 	+= e1000/e1000_cli.o

obj-$(CONFIG_CMD_AX_PWM) 	+= pwm/pwm_cli.o

obj-$(CONFIG_CMD_AX_RTC) 	+= rtc/rtc_cli.o

obj-$(CONFIG_CMD_AX_SGPIO) 	+= sgpio/sgpio_cli.o

obj-$(CONFIG_CMD_AX_SPI) 	+= spi/spi_cli.o
obj-$(CONFIG_CMD_AX_FLASH) 	+= flash/flash_cli.o

obj-$(CONFIG_CMD_AX_UART) 	+= uart/uart_cli.o

obj-$(CONFIG_CMD_AX_WDT) 	+= wdt/wdt_cli.o

obj-$(CONFIG_CMD_AX_USB) 	+= usb/usb_cli.o
obj-$(CONFIG_CMD_AX_USB) 	+= usb/usb_dev_cli.o

config CMD_AX_DIAG_RECORD_ADDR
	hex "ax_diag persistent result record address"
	default 0xF0000000
	help
	  DRAM address where ax_diag keeps the status of every testcase
	  (~13 KiB). U-Boot does not clear this area on boot, and the record
	  is flushed to DRAM before each test command runs, so after a crash,
	  hang + reset, or watchdog reset (with DRAM contents retained)
	  'ax_diag status' reports which test and sub-command was running.
	  Must not overlap U-Boot's relocation area or memory used by tests.

config CMD_AX_DIAG_ABORT
	bool "ax_diag: abort a running test on Ctrl+C or timeout"
	depends on HAVE_SETJMP
	select CYCLIC
	default y
	help
	  While 'ax_diag run' executes a test command, a cyclic hook (called
	  from udelay/mdelay -> schedule()) checks for Ctrl+C and for the
	  testcase timeout. When either fires, the command is abandoned with
	  longjmp() back to the runner, so no change is needed in the IP
	  drivers. Ctrl+C marks the test ABORTED, the timeout marks it
	  TIMEOUT, and the run continues with the next testcase.

	  Only wait loops that call udelay/mdelay/schedule() can be broken.
	  The aborted IP is left in whatever state it was in, so the next
	  test using it should re-initialise it.

config CMD_AX_SARADC
	bool "ax_saradc - Axiado SARADC diagnostics"
	depends on CMD_AX_DIAG
	help
	  This command provides access to SARADC board diagnostic tests.

config CMD_AX_EMMC
	bool "ax_emmc - Axiado eMMC diagnostics"
	depends on CMD_AX_DIAG
	help
	  This command provides access to eMMC board diagnostic tests.

config CMD_AX_ETH
	bool "ax_eth - Axiado Ethernet diagnostics"
	depends on CMD_AX_DIAG
	help
	  This command provides access to Ethernet (SGMII/RMII) diagnostic tests.

config CMD_AX_GPIO
	bool "ax_gpio - Axiado GPIO diagnostics"
	depends on CMD_AX_DIAG
	help
	  This command provides access to GPIO board diagnostic tests.

config CMD_AX_HDMI
	bool "ax_hdmi - Axiado HDMI diagnostics"
	depends on CMD_AX_DIAG
	help
	  This command provides access to HDMI board diagnostic tests.

config CMD_AX_NET
	bool "ax_net - Axiado HCP Ethernet controller bring-up test"
	depends on CMD_AX_DIAG && AXIADO_HCP_ETH
	help
	  'ax_net probe' probes the HCP controller, 'ax_net start' scans its
	  MDIO bus for PHYs.

config AX_NET_LWIP
	bool "lwIP IP stack for the HCP diag commands"
	depends on CMD_AX_NET
	help
	  Builds the lwIP library (lib/lwip/lwip) with a small port that runs
	  over the ax_eth_*() port API (no driver model, no net/ stack). The
	  IP is set with 'ax_net start <port> <speed> <ip>' (mask 255.255.255.0).
	  The HCP RX interrupt wakes the poll loop.

config CMD_AX_PING
	bool "ax_ping - ICMP echo through an HCP port (lwIP)"
	depends on AX_NET_LWIP
	help
	  'ax_ping <port> <host> [-c count] [-i interval] [-s size] [-W timeout]',
	  output like Linux ping.

config CMD_AX_IPERF
	bool "ax_iperf - iperf3 TCP client through an HCP port (lwIP)"
	depends on AX_NET_LWIP
	help
	  'ax_iperf <port> -c <server> [-p port] [-t sec] [-i sec] [-R]',
	  output like iperf3. Talks to an iperf3 server only.

config CMD_AX_MDIO
	bool "ax_mdio, ax_mii - Axiado MDIO bus and PHY tests"
	depends on CMD_AX_DIAG
	help
	  'ax_mdio' reads/writes/scans an MDIO bus, 'ax_mii' tests a PHY
	  (id, reset, config, link, register dump) through ax_phy.

config CMD_AX_IP
	bool "ax_ip - list the Axiado IP instances of this SoC"
	depends on CMD_AX_DIAG
	help
	  'ax_ip list [ip]' prints the instances of every IP (or one IP) that
	  the current SoC build supports, by calling each HAL's ax_<ip>_list().

config CMD_AX_I2C
	bool "ax_i2c - Axiado I2C diagnostics"
	depends on CMD_AX_DIAG
	depends on AXIADO_AX3005
	help
	  This command provides access to I2C board diagnostic tests.

config CMD_AX_I3C
	bool "ax_i3c - Axiado I3C diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to I3C board diagnostic tests.

config CMD_AX_JTAG
	bool "ax_jtag - Axiado Host JTAG diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to Host JTAG board diagnostic tests.

config CMD_AX_LTPI
	bool "ax_jtag - Axiado LTPI diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to LTPI board diagnostic tests.

config CMD_AX_MBX
	bool "ax_mbx - Axiado Hardware Mailbox diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	depends on AXIADO_AX3005
	help
	  This command provides access to Hardware Mailbox board diagnostic tests.

config CMD_AX_MEM
	bool "ax_mem - Axiado MEM diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to MEM board diagnostic tests.

config CMD_AX_MMU
	bool "ax_mmu - Axiado System MMU diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to System MMU (SMMU) board
	  diagnostic tests.

config CMD_AX_PCIE
	bool "ax_pcie - Axiado PCIE diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to PCIE board diagnostic tests.

config CMD_AX_NVME
	bool "ax_nvme - Axiado NVME diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	depends on CMD_AX_PCIE
	help
	  This command provides access to NVME board diagnostic tests.

config CMD_AX_E1000
	bool "ax_nvme - Axiado E1000 diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	depends on CMD_AX_PCIE
	help
	  This command provides access to E1000 board diagnostic tests.

config CMD_AX_PWM
	bool "ax_pwm - Axiado PWM diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to PWM board diagnostic tests.

config CMD_AX_RTC
	bool "ax_rtc - Axiado RTC diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to RTC board diagnostic tests.

config CMD_AX_SGPIO
	bool "ax_sgpio - Axiado SGPIO diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to SGPIO board diagnostic tests.

config CMD_AX_SPI
	bool "ax_spi - Axiado SPI diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to SPI board diagnostic tests.

config CMD_AX_FLASH
	bool "ax_flash - Axiado SPI Nor Flash diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to SPI Nor Flash board diagnostic tests.

config CMD_AX_EEPROM
	bool "ax_eeprom - Axiado Eeprom diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to epprom board diagnostic tests.

config CMD_AX_TSENS
	bool "ax_tmp - Axiado TMP75 diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to TMP75 board diagnostic tests.

config CMD_AX_VSENS
	bool "ax_ina - Axiado INA232 diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to INA232 board diagnostic tests.

config CMD_AX_MPM
	bool "ax_mpm - Axiado MPM3695 (I2C/I3C) diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command reads Temperature, input/output voltage and current
	  from the MPM3695 PMBus power module over I2C or I3C.

config CMD_AX_UART
	bool "ax_uart - Axiado UART diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to UART board diagnostic tests.

config CMD_AX_WDT
	bool "ax_wdt - Axiado WatchDog diagnostics"
	depends on ARCH_AXIADO
	depends on CMD_AX_DIAG
	help
	  This command provides access to WDT board diagnostic tests.

config CMD_AX_USB
	bool "ax_usb - Axiado USB diagnostics"
	depends on CMD_AX_DIAG
	help
	  This command provides access to USB board diagnostic tests.

config CMD_AX_TSADC
	bool "ax_tsadc - Axiado TSADC diagnostics"
	depends on CMD_AX_DIAG
	help
	  This command provides access to TSADC (temperature sensor)
	  board diagnostic tests.

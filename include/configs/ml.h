/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2021-2026 Axiado Corporation (or its affiliates).
 *
 * ml: AX3005 U-Boot that runs entirely from the 1 MiB A53 ML_SRAM
 * (ML_SRAM_0..3, AX3000_MEM_BASE_ADRS_ML_SRAM_0) at 0x48100000, with no
 * relocation (CONFIG_SKIP_RELOCATE). DDR is de-featured on ml: the only RAM
 * is the 1 MiB ML_SRAM.
 */

#ifndef __ML_H
#define __ML_H

#include <linux/sizes.h>

#define GICD_BASE		0x40400000
#define GICR_BASE		0x40500000

#define SYS_TIMER_CTRL		0x48016000
#define SYS_TIMER_ENABLE	0x1
#define SYS_TIMER_DISABLE	0x0

/*
 * A53 ML_SRAM (ML_SRAM_0..3): 0x48100000 - 0x481FFFFF
 *
 *   0x48100000  U-Boot image (text/rodata/data, then rela.dyn + appended DTB)
 *               with .bss overlaying rela.dyn
 *      ...      final stack (grows down), fdt copy, gd, bd, malloc heap,
 *               MMU tables: placed by board_init_f() going down from ram_top
 *   0x481F0000  ram_top. Everything above it is never handed to U-Boot:
 *   0x481F0000  early (pre-board_init_r) stack + gd + malloc_f, 48 KiB
 *   0x481FC000  ax_diag persistent record (CONFIG_CMD_AX_DIAG_RECORD_ADDR)
 *   0x48200000  end of ML_SRAM
 *
 * Because the early area sits above ram_top, it never overlaps the final
 * reservations, so the layout keeps working as the image grows.
 * u-boot.lds asserts that the image leaves room below the heap.
 */
#define ML_SRAM_BASE		0x48100000
#define ML_SRAM_SIZE		SZ_1M
#define ML_SRAM_RSVD_SIZE	SZ_64K
#define ML_SRAM_DIAG_REC_SIZE	SZ_16K

/* 1 GiB DDR for Linux, trained before U-Boot starts. The AX3005 owns 0x80000000-0xBFFFFFFF. */
#define ML_DDR_BASE		0xC0000000
#define ML_DDR_SIZE		SZ_1G

#define CFG_SYS_SDRAM_BASE	ML_SRAM_BASE
#define CFG_SYS_SDRAM_SIZE	(ML_SRAM_SIZE - ML_SRAM_RSVD_SIZE)

#define CFG_SYS_INIT_RAM_ADDR	(CFG_SYS_SDRAM_BASE + CFG_SYS_SDRAM_SIZE)
#define CFG_SYS_INIT_RAM_SIZE	(ML_SRAM_RSVD_SIZE - ML_SRAM_DIAG_REC_SIZE)

#define CFG_SYS_MAXARGS		64
#define CFG_SYS_BARGSIZE	CFG_SYS_CBSIZE

#define CONFIG_ENV_OVERWRITE


#ifdef CONFIG_BOOTARGS
#undef CONFIG_BOOTARGS
#endif
#define CONFIG_BOOTARGS			"console=ttyPS0,115200 " \
					"maxcpus=4 nr_cpus=4 earlycon " \
					"hugepages=16 root=/dev/ram rw " \
					"phram.phram=ramrofs"

#define CFG_SYS_BAUDRATE_TABLE	\
	{ 4800, 9600, 19200, 38400, 57600, 115200 }

#endif /* __ML_H */
/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2021-2026 Axiado Corporation (or its affiliates).
 *
 * mk: AX3005 U-Boot that runs entirely from the 1 MiB A53 on-chip SRAM
 * (OCM) at 0x40200000, with no relocation (CONFIG_SKIP_RELOCATE). DDR is
 * de-featured on mk: the only RAM is the 1 MiB OCM.
 */

#ifndef __MK_H
#define __MK_H

#include <linux/sizes.h>

#define GICD_BASE		0x40400000
#define GICR_BASE		0x40500000

#define SYS_TIMER_CTRL		0x48016000
#define SYS_TIMER_ENABLE	0x1
#define SYS_TIMER_DISABLE	0x0

/*
 * A53 OCM (AX3000_MEM_BASE_ADRS_SRAM): 0x40200000 - 0x402FFFFF
 *
 *   0x40200000  U-Boot image (text/rodata/data, then rela.dyn + appended DTB)
 *               with .bss overlaying rela.dyn
 *      ...      final stack (grows down), fdt copy, gd, bd, malloc heap,
 *               MMU tables: placed by board_init_f() going down from ram_top
 *   0x402F0000  ram_top. Everything above it is never handed to U-Boot:
 *   0x402F0000  early (pre-board_init_r) stack + gd + malloc_f, 48 KiB
 *   0x402FC000  ax_diag persistent record (CONFIG_CMD_AX_DIAG_RECORD_ADDR)
 *   0x40300000  end of OCM
 *
 * Because the early area sits above ram_top, it never overlaps the final
 * reservations, so the layout keeps working as the image grows.
 * u-boot.lds asserts that the image leaves room below the heap.
 */
#define MK_OCM_BASE		0x40200000
#define MK_OCM_SIZE		SZ_1M
#define MK_OCM_RSVD_SIZE	SZ_64K
#define MK_OCM_DIAG_REC_SIZE	SZ_16K

#define CFG_SYS_SDRAM_BASE	MK_OCM_BASE
#define CFG_SYS_SDRAM_SIZE	(MK_OCM_SIZE - MK_OCM_RSVD_SIZE)

#define CFG_SYS_INIT_RAM_ADDR	(CFG_SYS_SDRAM_BASE + CFG_SYS_SDRAM_SIZE)
#define CFG_SYS_INIT_RAM_SIZE	(MK_OCM_RSVD_SIZE - MK_OCM_DIAG_REC_SIZE)

#define CFG_SYS_MAXARGS		64
#define CFG_SYS_BARGSIZE	CFG_SYS_CBSIZE

#define CONFIG_ENV_OVERWRITE


#ifdef CONFIG_BOOTARGS
#undef CONFIG_BOOTARGS
#endif
#define CONFIG_BOOTARGS			"console=ttyPS3,115200 " \
					"maxcpus=4 nr_cpus=4 earlycon " \
					"hugepages=16 root=/dev/ram rw " \
					"phram.phram=ramrofs"

#define CFG_SYS_BAUDRATE_TABLE	\
	{ 4800, 9600, 19200, 38400, 57600, 115200 }

#endif /* __MK_H */

/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2021-2026 Axiado Corporation (or its affiliates).
 *
 * mk: mK U-Boot that runs entirely from the A35 on-chip SRAM (OCM0-3), from the
 * CPU reset address 0x80202000 up, with no relocation (CONFIG_SKIP_RELOCATE). There is no DDR
 * on mk: the only RAM is this OCM (2 MiB - 8 KiB). Addresses: doc/mK_Base_addr.md.
 */

#ifndef __MK_H
#define __MK_H

#include <linux/sizes.h>

#define GICD_BASE		0x80600000
#define GICR_BASE		0x80640000

/* A35 SYSCNT (CNTCR) */
#define SYS_TIMER_CTRL		0x80502000
#define SYS_TIMER_ENABLE	0x1
#define SYS_TIMER_DISABLE	0x0

/*
 * A35 OCM (AX3000_MEM_BASE_ADRS_OCM0-3): 0x80200000 - 0x803FFFFF
 *
 *   0x80200000  8 KiB below the CPU reset address, not part of U-Boot's RAM
 *   0x80202000  CPU reset address = CONFIG_TEXT_BASE: U-Boot image
 *               (text/rodata/data, then rela.dyn + appended DTB) with .bss
 *               overlaying rela.dyn
 *      ...      final stack (grows down), fdt copy, gd, bd, malloc heap,
 *               MMU tables: placed by board_init_f() going down from ram_top
 *   0x803F0000  ram_top. Everything above it is never handed to U-Boot:
 *   0x803F0000  early (pre-board_init_r) stack + gd + malloc_f, 48 KiB
 *   0x803FC000  ax_diag persistent record (CONFIG_CMD_AX_DIAG_RECORD_ADDR)
 *   0x80400000  end of OCM (HCP MEM follows)
 *
 * Because the early area sits above ram_top, it never overlaps the final
 * reservations, so the layout keeps working as the image grows.
 * u-boot.lds asserts that the image leaves room below the heap.
 */
#define MK_OCM_BASE		0x80202000
#define MK_OCM_SIZE		(SZ_2M - 0x2000)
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

#define CFG_SYS_BAUDRATE_TABLE	\
	{ 4800, 9600, 19200, 38400, 57600, 115200 }

#endif /* __MK_H */

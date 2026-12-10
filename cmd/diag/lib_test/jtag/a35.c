// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Cortex-A35 (ARMv8-A) core 0 over the Host JTAG DAP.
 * On the new chip the A35 cluster replaces the A53 behind the same
 * PERIPH APB-AP 0x2000, with the same per-core CoreSight layout
 * (core N debug 0x810000 + N * 0x100000, CTI 0x820000 + N * 0x100000);
 * memory (md/mw/load) goes through the AXI MEM-AP 0x4000.
 * Halt/run/step/regs are the shared ARMv8 external-debug code (armv8_dbg.c).
 */

#include <linux/types.h>

#include "armv8_dbg.h"
#include "jtag_dap.h"
#include "jtag_target.h"

#define JTAG_A35_AP		0x2000U
#define A35_DBG_BASE		0x810000U
#define A35_CTI_BASE		0x820000U

/* Core 0 only for now; other cores = new descriptors + targets */
static const struct armv8_core a35_core0 = {
	.name		= "A35 core0",
	.ap		= JTAG_A35_AP,
	.dbg		= A35_DBG_BASE,
	.cti		= A35_CTI_BASE,
	.aarch64	= true,
};

static int a35_probe(void)
{
	return armv8_probe(&a35_core0);
}

static int a35_halt(void)
{
	return armv8_halt(&a35_core0);
}

static int a35_run(void)
{
	return armv8_run(&a35_core0);
}

static int a35_step(void)
{
	return armv8_step(&a35_core0);
}

static int a35_state(void)
{
	return armv8_state(&a35_core0);
}

static int a35_regs(void)
{
	return armv8_regs(&a35_core0);
}

static int a35_reg_read(u32 n, u64 *v)
{
	return armv8_reg_read(&a35_core0, n, v);
}

static int a35_reg_write(u32 n, u64 v)
{
	return armv8_reg_write(&a35_core0, n, v);
}

/* md/mw/load use the AXI MEM-AP; writes (image loads) need the core halted */
static int a35_mem_check(bool write)
{
	int ret;

	if (write) {
		ret = armv8_require_halt(&a35_core0);
		if (ret)
			return ret;
	}
	return mem_ap_open(JTAG_AXI_MEM_AP);
}

const struct ax_jtag_target ax_jtag_target_a35 = {
	.name		= "a35",
	.desc		= "Cortex-A35 core0 via APB-AP 0x2000",
	.ap		= JTAG_A35_AP,
	.mem_ap		= JTAG_AXI_MEM_AP,
	.reg64		= true,
	.probe		= a35_probe,
	.halt		= a35_halt,
	.run		= a35_run,
	.step		= a35_step,
	.state		= a35_state,
	.regs		= a35_regs,
	.reg_read	= a35_reg_read,
	.reg_write	= a35_reg_write,
	.mem_check	= a35_mem_check,
};

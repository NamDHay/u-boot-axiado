// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2021-2026 Axiado Corporation (or its affiliates).
 */

#include <config.h>
#include <dm.h>
#include <init.h>
#include <asm/global_data.h>
#include <asm/armv8/mmu.h>
#include <asm/io.h>
#include <asm/spin_table.h>
#include <asm/system.h>
#include <fdt_support.h>
#include <asm/cache.h>
#include <env.h>
#include <command.h>
#include <irq_func.h>
#include <asm/gic-v3.h>

DECLARE_GLOBAL_DATA_PTR;

#define MK_DEVICE_ATTRS	(PTE_BLOCK_MEMTYPE(MT_DEVICE_NGNRNE) | \
			 PTE_BLOCK_NON_SHARE | PTE_BLOCK_PXN | PTE_BLOCK_UXN)
#define MK_NORMAL_ATTRS	(PTE_BLOCK_MEMTYPE(MT_NORMAL) | PTE_BLOCK_INNER_SHARE)

/*
 * Same layout as SCM3005, minus DDR (de-featured on mk): the A53 OCM, where
 * this U-Boot runs, is the only Normal memory. Everything else below 4 GiB
 * is peripherals.
 */
static struct mm_region axiado_mk_mem_map[] = {
	{ /* Peripherals below the OCM */
	  .virt = 0x00000000UL,
	  .phys = 0x00000000UL,
	  .size = MK_OCM_BASE,
	  .attrs = MK_DEVICE_ATTRS },
	{ /* A53 OCM: U-Boot text/data/bss/heap/stack + diag record */
	  .virt = MK_OCM_BASE,
	  .phys = MK_OCM_BASE,
	  .size = MK_OCM_SIZE,
	  .attrs = MK_NORMAL_ATTRS },
	{ /* Peripherals above the OCM, up to 4 GiB */
	  .virt = MK_OCM_BASE + MK_OCM_SIZE,
	  .phys = MK_OCM_BASE + MK_OCM_SIZE,
	  .size = 0x100000000UL - (MK_OCM_BASE + MK_OCM_SIZE),
	  .attrs = MK_DEVICE_ATTRS },
	{ /* 0x5_0000_0000 to 0x5_7FFF_FFFF: peripherals */
	  .virt = 0x500000000UL,
	  .phys = 0x500000000UL,
	  .size = SZ_2G,
	  .attrs = MK_DEVICE_ATTRS },
	{ /* 0x5_8000_0000 to 0x5_FFFF_FFFF: PCIe ECAM + mem window */
	  .virt = 0x580000000UL,
	  .phys = 0x580000000UL,
	  .size = SZ_2G,
	  .attrs = MK_DEVICE_ATTRS },
	{ /* 0x6_0000_0000 to 0x6_7FFF_FFFF: peripherals */
	  .virt = 0x600000000UL,
	  .phys = 0x600000000UL,
	  .size = SZ_2G,
	  .attrs = MK_DEVICE_ATTRS },
	{ /* 0x6_8000_0000 to 0x6_FFFF_FFFF: PCIe ECAM + mem window */
	  .virt = 0x680000000UL,
	  .phys = 0x680000000UL,
	  .size = SZ_2G,
	  .attrs = MK_DEVICE_ATTRS },
	{ /* 0x7_0000_0000 to 0x7_7FFF_FFFF: peripherals */
	  .virt = 0x700000000UL,
	  .phys = 0x700000000UL,
	  .size = SZ_2G,
	  .attrs = MK_DEVICE_ATTRS },
	{ /* 0x7_8000_0000 to 0x7_FFFF_FFFF: PCIe ECAM + mem window */
	  .virt = 0x780000000UL,
	  .phys = 0x780000000UL,
	  .size = SZ_2G,
	  .attrs = MK_DEVICE_ATTRS },
	{
		0,
	}
};

struct mm_region *mem_map = axiado_mk_mem_map;

#ifdef CONFIG_MISC_INIT_R

/**
 * @brief Configure Board Specific parts
 *
 * @param void
 *
 * @return int
 */
int misc_init_r(void)
{
	int ret = 0;
	/* ret = run_command("setmac", 0); */
	return ret;
}
#endif

/*
 * Accept any FIT configuration name - the board loads a single FIT image
 * and the first matching config is used.
 */
int board_fit_config_name_match(const char *name)
{
	return 0;
}

/**
 * @brief Board-specific FDT fixup to restore correct cpu-release-addr
 *
 * arch_fixup_fdt() calls spin_table_update_dt() which overwrites
 * cpu-release-addr. Put back the address of spin_table_cpu_release_addr
 * that the secondary cores actually poll. mk runs without relocation
 * (reloc_off = 0), so that is its OCM link address.
 *
 * @param blob: FDT blob
 * @param bd: Board data pointer
 * @return 0 on success
 */
int ft_board_setup(void *blob, struct bd_info *bd)
{
	int cpus_offset, offset;
	const char *prop;
	int ret;
	u64 cpu_release_addr = (u64)&spin_table_cpu_release_addr - gd->reloc_off;

	cpus_offset = fdt_path_offset(blob, "/cpus");
	if (cpus_offset < 0)
		return 0;

	for (offset = fdt_first_subnode(blob, cpus_offset); offset >= 0;
	     offset = fdt_next_subnode(blob, offset)) {
		prop = fdt_getprop(blob, offset, "device_type", NULL);
		if (!prop || strcmp(prop, "cpu"))
			continue;

		prop = fdt_getprop(blob, offset, "enable-method", NULL);
		if (!prop || strcmp(prop, "spin-table"))
			continue;

		ret = fdt_setprop_u64(blob, offset, "cpu-release-addr",
				      cpu_release_addr);
		if (ret) {
			printf("WARNING: Failed to restore cpu-release-addr\n");
			return ret;
		}
	}

	return 0;
}

/*
 * U-Boot's RAM is the OCM (minus the reserved top). Its size is fixed, so
 * don't probe it with get_ram_size(): that writes to the memory that
 * U-Boot is running from.
 */
int dram_init(void)
{
	gd->ram_size = CFG_SYS_SDRAM_SIZE;
	return 0;
}

/* No DDR on mk: the one bank is the OCM, including the reserved top. */
int dram_init_banksize(void)
{
	gd->bd->bi_dram[0].start = MK_OCM_BASE;
	gd->bd->bi_dram[0].size = MK_OCM_SIZE;
	return 0;
}

/*
 * timer_init - enable the AX3005 platform system timer
 *
 * CNTFRQ_EL0 is already set by arch/arm/cpu/armv8/start.S using
 * CONFIG_COUNTER_FREQUENCY from the defconfig.
 */
int timer_init(void)
{
	writel(SYS_TIMER_ENABLE, SYS_TIMER_CTRL);
	return 0;
}

#ifdef CONFIG_GIC_V3_ITS

int ls_gic_rd_tables_init(void)
{
    int ret;
    struct udevice *dev;
    fdt_addr_t gicd_base, gicr_base;

    ret = uclass_first_device_err(UCLASS_IRQ, &dev);
    if (ret)
        return ret;

    gicd_base = dev_read_addr_index(dev, 0);
    gicr_base = dev_read_addr_index(dev, 1);

    ret = gicv3_cpu_init();
    if (ret)
        debug("%s: failed to init gic\n", __func__);

    return ret;
}
#endif



int board_init(void)
{
    ls_gic_rd_tables_init();
    enable_interrupts();
    return 0;
}

#define AX3000_CSR_BASE_ADRS_CLKRST 0x40000000
void reset_cpu(void)
{
	writel(0xFFFFFF00, AX3000_CSR_BASE_ADRS_CLKRST + 0x4C);
	writel(0xFFFFFF03, AX3000_CSR_BASE_ADRS_CLKRST + 0x4C);
}

void enable_caches(void)
{
    printf("Cache: Enable\n");
    icache_enable();
    dcache_enable();
}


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

#define ML_DEVICE_ATTRS	(PTE_BLOCK_MEMTYPE(MT_DEVICE_NGNRNE) | \
			 PTE_BLOCK_NON_SHARE | PTE_BLOCK_PXN | PTE_BLOCK_UXN)
#define ML_NORMAL_ATTRS	(PTE_BLOCK_MEMTYPE(MT_NORMAL) | PTE_BLOCK_INNER_SHARE)

/*
 * Same layout as SCM3005, but with 1 GiB of DDR at 0x80000000 instead of 2 GiB.
 * Normal memory is the A53 ML_SRAM, where this U-Boot runs, and the DDR (for
 * Linux). Everything else below 4 GiB is peripherals.
 */
static struct mm_region axiado_ml_mem_map[] = {
	{ /* Peripherals below the ML_SRAM */
	  .virt = 0x00000000UL,
	  .phys = 0x00000000UL,
	  .size = ML_SRAM_BASE,
	  .attrs = ML_DEVICE_ATTRS },
	{ /* A53 ML_SRAM: U-Boot text/data/bss/heap/stack + diag record */
	  .virt = ML_SRAM_BASE,
	  .phys = ML_SRAM_BASE,
	  .size = ML_SRAM_SIZE,
	  .attrs = ML_NORMAL_ATTRS },
	{ /* Peripherals between the ML_SRAM and the DDR */
	  .virt = ML_SRAM_BASE + ML_SRAM_SIZE,
	  .phys = ML_SRAM_BASE + ML_SRAM_SIZE,
	  .size = ML_DDR_BASE - (ML_SRAM_BASE + ML_SRAM_SIZE),
	  .attrs = ML_DEVICE_ATTRS },
	{ /* DDR: Linux kernel, DTB, initrd */
	  .virt = ML_DDR_BASE,
	  .phys = ML_DDR_BASE,
	  .size = ML_DDR_SIZE,
	  .attrs = ML_NORMAL_ATTRS },
	{ /* Peripherals above the DDR, up to 4 GiB */
	  .virt = ML_DDR_BASE + ML_DDR_SIZE,
	  .phys = ML_DDR_BASE + ML_DDR_SIZE,
	  .size = 0x100000000UL - (ML_DDR_BASE + ML_DDR_SIZE),
	  .attrs = ML_DEVICE_ATTRS },
	{ /* 0x5_0000_0000 to 0x5_7FFF_FFFF: peripherals */
	  .virt = 0x500000000UL,
	  .phys = 0x500000000UL,
	  .size = SZ_2G,
	  .attrs = ML_DEVICE_ATTRS },
	{ /* 0x5_8000_0000 to 0x5_FFFF_FFFF: PCIe ECAM + mem window */
	  .virt = 0x580000000UL,
	  .phys = 0x580000000UL,
	  .size = SZ_2G,
	  .attrs = ML_DEVICE_ATTRS },
	{ /* 0x6_0000_0000 to 0x6_7FFF_FFFF: peripherals */
	  .virt = 0x600000000UL,
	  .phys = 0x600000000UL,
	  .size = SZ_2G,
	  .attrs = ML_DEVICE_ATTRS },
	{ /* 0x6_8000_0000 to 0x6_FFFF_FFFF: PCIe ECAM + mem window */
	  .virt = 0x680000000UL,
	  .phys = 0x680000000UL,
	  .size = SZ_2G,
	  .attrs = ML_DEVICE_ATTRS },
	{ /* 0x7_0000_0000 to 0x7_7FFF_FFFF: peripherals */
	  .virt = 0x700000000UL,
	  .phys = 0x700000000UL,
	  .size = SZ_2G,
	  .attrs = ML_DEVICE_ATTRS },
	{ /* 0x7_8000_0000 to 0x7_FFFF_FFFF: PCIe ECAM + mem window */
	  .virt = 0x780000000UL,
	  .phys = 0x780000000UL,
	  .size = SZ_2G,
	  .attrs = ML_DEVICE_ATTRS },
	{
		0,
	}
};

struct mm_region *mem_map = axiado_ml_mem_map;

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
 * that the secondary cores actually poll. ml runs without relocation
 * (reloc_off = 0), so that is its ML_SRAM link address.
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
 * RAM is the ML_SRAM plus the DDR. Both sizes are fixed, so don't probe them
 * with get_ram_size(): that writes to the memory that U-Boot is running from.
 * The DDR must already be trained when U-Boot starts.
 */
int dram_init(void)
{
	gd->ram_size = ML_SRAM_SIZE + ML_DDR_SIZE;
	return 0;
}

/*
 * U-Boot runs in place from the ML_SRAM, so keep ram_top (and with it the
 * stack, heap and MMU tables) at the top of the ML_SRAM instead of the DDR.
 */
phys_addr_t board_get_usable_ram_top(phys_size_t total_size)
{
	return CFG_SYS_SDRAM_BASE + CFG_SYS_SDRAM_SIZE;
}

/* Bank 0 is the ML_SRAM, including the reserved top; bank 1 is the DDR. */
int dram_init_banksize(void)
{
	gd->bd->bi_dram[0].start = ML_SRAM_BASE;
	gd->bd->bi_dram[0].size = ML_SRAM_SIZE;
	gd->bd->bi_dram[1].start = ML_DDR_BASE;
	gd->bd->bi_dram[1].size = ML_DDR_SIZE;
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
    /* printf("Cache: Enable\n"); */
    /* icache_enable(); */
    /* dcache_enable(); */
    printf("Cache: Disable\n");
}

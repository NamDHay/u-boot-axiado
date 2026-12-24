// SPDX-License-Identifier: GPL-2.0+
/*
 * mK SMMU instances and DMA clients (data only). No SMMU in the mK address map: ax_mmu_get() returns NULL (-ENODEV), ax_mmu_count() is 0
 * Instance irq is 0: the interrupt sheet does not say which smmu_intr[] belongs to which block.
 */

#include "ax_diag.h"
#include "ax_mmu.h"



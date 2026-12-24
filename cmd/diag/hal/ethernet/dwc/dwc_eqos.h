/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */
#ifndef __DWC_EQOS_H
#define __DWC_EQOS_H

#include "ax_net.h"

/*
 * One MAC per controller. Add it to base/<soc>/eth_map.c with a free id (< AX_ETH_MAX):
 *   AX_ETH_DESC(id, base, 0, 0, pinmux, csr_clk_hz, 1, &dwc_eqos_driver);
 * csr_clk_hz sets the MDC divider and the 1 us tick.
 */
extern const struct ax_eth_driver dwc_eqos_driver;

#endif /* __DWC_EQOS_H */

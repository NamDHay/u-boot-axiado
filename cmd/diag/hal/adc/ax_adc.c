// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>

#include "ax_adc.h"

__weak struct ax_adc_ops saradc;
__weak struct ax_adc_ops tsadc;

// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <stdio.h>
#include <rand.h>
#include <time.h>

#include "ax_net.h"

__weak struct ax_eth_ops eth;

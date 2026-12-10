/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * Return values of the ax_<ip> diag commands.
 *
 * HAL functions return negative AX_<IP>_ERR codes (-AX_<IP>_ERR_x). A
 * command returns the same code as a POSITIVE value (AX_<IP>_ERR_x) so it
 * can never be confused with CMD_RET_USAGE (-1). 'ax_diag status' shows it
 * as e.g. FAIL[5].
 */

#ifndef __AX_CMD_RET_H
#define __AX_CMD_RET_H

/* Command return value for a failed HAL call (never 0 for an error) */
static inline int ax_cmd_ret(int err)
{
	if (err < 0)
		err = -err;

	return err ? err : 1;
}

#endif /* __AX_CMD_RET_H */

/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * EIP-197 packet path of the HCP: frames go MAC <-> EIP-197 inline <-> CPU
 * rings (CDR 0 for TX, RDR 0 for RX). It replaces the SHIM host FIFO.
 *
 * Polled, one CPU, plain bypass (no IPsec). See eip_priv.h for the layout.
 */
#ifndef __EIP_API_H
#define __EIP_API_H

#include <linux/types.h>

/*
 * Bring the engine up once (firmware, classifier, rings). Later calls return 0.
 * The MAC side (inline command token, TDEST mask) is done by shim_mac_init().
 */
int eip_init(void);

/* Queue one frame for MAC @mac_idx (0 = 10G, 1-4 = 1G). 0 or -errno. */
int eip_send(u8 mac_idx, const void *frame, u32 len);

/* Copy the next received frame to @buf. Length, 0 when none, or -errno. */
int eip_recv(void *buf, u32 max_len);

/* Wait until a frame is pending or @timeout_ms passed. 1 pending, 0 timeout. */
int eip_wait_rx(uint timeout_ms);

/* Print every frame taken from the RDR (result descriptor and payload). */
void eip_rx_dump_set(bool on);

/* Software counters, in the order of eip_stat_names[]. */
#define EIP_STAT_COUNT	6
extern const char eip_stat_names[EIP_STAT_COUNT][32];
void eip_get_stats(u64 data[EIP_STAT_COUNT]);

/* Print the engine option registers and the ring state. */
void eip_print_status(void);

#endif /* __EIP_API_H */

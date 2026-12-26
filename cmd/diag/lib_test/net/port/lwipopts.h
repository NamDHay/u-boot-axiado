/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * lwIP options for the diag net port: raw API (NO_SYS), IPv4, ARP, ICMP
 * (raw pcb for ax_ping), TCP (ax_iperf). Based on lib/lwip/u-boot/lwipopts.h.
 */
#ifndef AX_LWIPOPTS_H
#define AX_LWIPOPTS_H

#include <linux/kconfig.h>

#define LWIP_TESTMODE                   0
#define LWIP_NOASSERT                   1
#define LWIP_ASSERT(message, assertion)

#include "lwip/debug.h"

#define SYS_LIGHTWEIGHT_PROT            0
#define NO_SYS                          1

#define LWIP_IPV4                       1
#define LWIP_IPV6                       0

#define MEM_ALIGNMENT                   8

#define LWIP_ARP                        1
#define ARP_TABLE_SIZE                  4
#define ARP_QUEUEING                    1

#define IP_FORWARD                      0
#define IP_REASSEMBLY                   0
#define IP_FRAG                         0
#define IP_DEFAULT_TTL                  64

#define LWIP_ICMP                       1
#define LWIP_RAW                        1
#define LWIP_DHCP                       0
#define LWIP_AUTOIP                     0
#define LWIP_SNMP                       0
#define LWIP_IGMP                       0
#define LWIP_DNS                        0
#define LWIP_UDP                        0

#define LWIP_TCP                        1
#define TCP_MSS                         1460
/*
 * 1 Gbit/s needs window >= rate * RTT; 44 segments is the most without window
 * scaling. Only the EIP rings can hold that many frames.
 */
#ifdef CONFIG_AXIADO_HCP_DATAPATH_EIP
#define TCP_WND                         (44 * TCP_MSS)
#else
#define TCP_WND                         (8 * TCP_MSS)
#endif
#define TCP_SND_BUF                     TCP_WND
#define MEMP_NUM_TCP_SEG                32

#define PBUF_POOL_SIZE                  8
#define PBUF_LINK_HLEN                  14
#define PBUF_POOL_BUFSIZE               LWIP_MEM_ALIGN_SIZE(TCP_MSS + 40 + PBUF_LINK_HLEN)

#define LWIP_HAVE_LOOPIF                0
#define LWIP_NETCONN                    0
#define LWIP_SOCKET                     0
#define LWIP_STATS                      0
#define LWIP_TCPIP_CORE_LOCKING         0
#define LWIP_NETIF_LOOPBACK             0
#define LWIP_DISABLE_MEMP_SANITY_CHECKS 1

/* use malloc instead of pools */
#define MEMP_MEM_MALLOC                 1
#define MEMP_MEM_INIT                   1
#define MEM_LIBC_MALLOC                 1

#endif /* AX_LWIPOPTS_H */

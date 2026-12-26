/* SPDX-License-Identifier: GPL-2.0 */
/* lwIP compiler/platform glue, same as lib/lwip/u-boot/arch/cc.h minus the apps */
#ifndef AX_LWIP_ARCH_CC_H
#define AX_LWIP_ARCH_CC_H

#include <linux/types.h>
#include <linux/kernel.h>
#include <vsprintf.h>
#include <rand.h>
#include <time.h>

#define LWIP_ERRNO_INCLUDE <errno.h>

#define LWIP_ERRNO_STDINCLUDE	1
#define LWIP_NO_UNISTD_H 1
#define LWIP_TIMEVAL_PRIVATE 1

/* local port and ISN: no libc rand here, the us timer is enough for a diag */
#define LWIP_RAND() ((u32_t)timer_get_us() * 2654435761U)

#define atoi(str) (int)dectoul(str, NULL)

/* lwIP's own loop adds only 2 bytes per turn, and every TCP payload byte goes through it */
u16 ax_lwip_chksum(const void *data, int len);
#define LWIP_CHKSUM ax_lwip_chksum

#ifdef CONFIG_ARM64
void ax_lwip_memcpy(void *dst, const void *src, size_t len);
#define MEMCPY(dst, src, len) ax_lwip_memcpy(dst, src, len)
#endif

#define LWIP_DONT_PROVIDE_BYTEORDER_FUNCTIONS

#define LWIP_PLATFORM_ASSERT(x) do { \
	printf("Assertion \"%s\" failed at line %d in %s\n", \
	       x, __LINE__, __FILE__); } while (0)

#define LWIP_ERR_T int
#define LWIP_CONST_CAST(target_type, val) ((target_type)((uintptr_t)val))

#if defined(CONFIG_SYS_BIG_ENDIAN)
#define BYTE_ORDER BIG_ENDIAN
#endif

#endif /* AX_LWIP_ARCH_CC_H */

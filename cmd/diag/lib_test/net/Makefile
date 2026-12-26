# SPDX-License-Identifier: GPL-2.0+
# lwIP core from lib/lwip/lwip (compiled here, no NET_LWIP needed) + the diag port

ccflags-y += $(addprefix -I,$(shell find $(srctree)/cmd/diag \( -name eip_linux -o -name eip_sample \) -prune -o -type d -print)) \
	-I$(srctree)/lib/lwip/lwip/src/include

# per-frame code: speed matters more than size here
ccflags-y += -O2

LWIP_SRC := ../../../../lib/lwip/lwip/src

obj-y += ax_lwip.o ax_lwip_dev.o
obj-$(CONFIG_CMD_AX_PING) += ax_ping_cli.o
obj-$(CONFIG_CMD_AX_IPERF) += ax_iperf_cli.o

obj-y += $(LWIP_SRC)/core/def.o
obj-y += $(LWIP_SRC)/core/init.o
obj-y += $(LWIP_SRC)/core/inet_chksum.o
obj-y += $(LWIP_SRC)/core/ip.o
obj-y += $(LWIP_SRC)/core/mem.o
obj-y += $(LWIP_SRC)/core/memp.o
obj-y += $(LWIP_SRC)/core/netif.o
obj-y += $(LWIP_SRC)/core/pbuf.o
obj-y += $(LWIP_SRC)/core/raw.o
obj-y += $(LWIP_SRC)/core/stats.o
obj-y += $(LWIP_SRC)/core/sys.o
obj-y += $(LWIP_SRC)/core/tcp.o
obj-y += $(LWIP_SRC)/core/tcp_in.o
obj-y += $(LWIP_SRC)/core/tcp_out.o
obj-y += $(LWIP_SRC)/core/timeouts.o
obj-y += $(LWIP_SRC)/core/ipv4/etharp.o
obj-y += $(LWIP_SRC)/core/ipv4/icmp.o
obj-y += $(LWIP_SRC)/core/ipv4/ip4.o
obj-y += $(LWIP_SRC)/core/ipv4/ip4_addr.o
obj-y += $(LWIP_SRC)/core/ipv4/ip4_frag.o
obj-y += $(LWIP_SRC)/netif/ethernet.o

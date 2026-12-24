// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#ifndef __PCIE_H
#define __PCIE_H

#include <stdio.h>
#include <stdbool.h>
#include <irq_func.h>
#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>

struct ax_pcie_bar {
	u64 addr;
	u64 size;
	bool is_io;
	bool is_64bit;
	bool prefetch;
	int index;
};

struct ax_pci_region {
	void __iomem *bus_start;	/* Start on the bus */
	void __iomem *phys_start;	/* Start in physical address space */
	size_t size;			/* Size */
	unsigned long flags;		/* Resource flags */
};

struct ax_pcie_msi {
	u64 address;
	u16 data;

	u8 vector;
    u8 mme;          /* MME encoding: 0..5 */
    u8 nr_vectors;   /* Requested messages: 1, 2, 4, 8, 16, 32 */

    void (*handler)(void *arg);
    void *arg;

	bool enabled;
};


#define AX_PCIE_MAX	3

struct ax_pcie_ctrl;
struct ax_pcie_ops;

/* Vendor backend, one per vendor. Never knows ids or SoC addresses. */
struct ax_pcie_driver {
	const char *name;
	const struct ax_pcie_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_pcie_desc {
	uint id;
	phys_addr_t base;
	int irq;				/* 0: none / unknown */
	const char *pinmux;			/* name for ax_pinmux_set_state(), or NULL */
	u32 ref_clk_hz;
	const struct ax_pcie_driver *drv;
};

/* Runtime instance */
struct ax_pcie_ctrl {
	const struct ax_pcie_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state */
	bool probed;
};

#define AX_PCIE_DESC(_id, _base, _irq, _pinmux, _clk, _drv)		\
	ll_entry_declare(struct ax_pcie_desc, pcie_##_id, ax_pcie_desc) = {	\
		.id = (_id), .base = (_base), .irq = (_irq),		\
		.pinmux = (_pinmux), .ref_clk_hz = (_clk), .drv = (_drv),	\
	}

struct ax_pcie_ctrl *ax_pcie_get(uint id);	/* NULL: no controller/driver */
int ax_pcie_list(void);				/* print id -> driver map */

#define AX_PCIE_CALL(id, op, ...)					\
({								\
	struct ax_pcie_ctrl *__c = ax_pcie_get(id);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS;	\
	__r;								\
})

/* Vendor backend. id = port number (1: x1, 2: x2). */
struct ax_pcie_ops {
	int (*probe)(struct ax_pcie_ctrl *c);		/* once, on first use; optional */
	/* Common function */
	int (*init)(struct ax_pcie_ctrl *c, u8 controller_mode, u8 speed);
	int (*reset)(struct ax_pcie_ctrl *c);
	int (*debug_print)(struct ax_pcie_ctrl *c);

	/* RP function */
	int (*get_regions)(struct ax_pcie_ctrl *c,
			   struct ax_pci_region **regions,
			   int *region_cnt);

	int (*cfg_read)(struct ax_pcie_ctrl *c, u8 bus, u8 dev, u8 func,
			u16 offset, u32 *val);

	int (*cfg_write)(struct ax_pcie_ctrl *c, u8 bus, u8 dev, u8 func,
			 u16 offset, u32 val);

	int (*mem_read)(struct ax_pcie_ctrl *c, u64 offset, void *buf, size_t len);
	int (*mem_write)(struct ax_pcie_ctrl *c, u64 offset, const void *buf,
			 size_t len);
	struct ax_pcie_msi *(*request_msi_handle)(struct ax_pcie_ctrl *c,
						  interrupt_handler_t *handler,
						  void *arg, u8 nr_vectors);
	int (*release_msi_handle)(struct ax_pcie_ctrl *c, u64 address, u16 data);

	/* EP function */
	int (*set_msi)(struct ax_pcie_ctrl *c, uint func_num, uint interrupt);
	int (*ep_outbound)(struct ax_pcie_ctrl *c, u8 pf, u64 host_addr, u64 size,
			   u64 *axi_addr);
};


/*
 * Common
 */
static inline int ax_pcie_init(u8 port, u8 controller_mode, u8 speed)
{
	return AX_PCIE_CALL(port, init, controller_mode, speed);
}

static inline int ax_pcie_debug_print(u8 port)
{
	return AX_PCIE_CALL(port, debug_print);
}

/*
 * PCIe Configuration Space
 */
static inline int ax_pcie_cfg_read(int port, u8 bus, u8 dev, u8 func,
				   u16 offset, u32 *val)
{
	return AX_PCIE_CALL(port, cfg_read, bus, dev, func, offset, val);
}

static inline int ax_pcie_cfg_write(int port, u8 bus, u8 dev, u8 func,
				    u16 offset, u32 val)
{
	return AX_PCIE_CALL(port, cfg_write, bus, dev, func, offset, val);
}

/*
 * Read 8-bit configuration register
 */
static inline int ax_pcie_cfg_read8(int port, u8 bus, u8 dev, u8 func,
				    u16 offset, u8 *val)
{
	u32 temp;
	u32 shift;
	int ret;

	shift = (offset & 0x3) * 8;

	ret = ax_pcie_cfg_read(port, bus, dev, func,
			       offset & ~0x3, &temp);
	if (ret)
		return ret;

	*val = (u8)(temp >> shift);

	return 0;
}

/*
 * Write 8-bit configuration register
 */
static inline int ax_pcie_cfg_write8(int port, u8 bus, u8 dev, u8 func,
				     u16 offset, u8 val)
{
	u32 temp;
	u32 shift;
	u32 mask;
	int ret;

	shift = (offset & 0x3) * 8;
	mask = 0xffU << shift;

	ret = ax_pcie_cfg_read(port, bus, dev, func,
			       offset & ~0x3, &temp);
	if (ret)
		return ret;

	temp = (temp & ~mask) | ((u32)val << shift);

	return ax_pcie_cfg_write(port, bus, dev, func,
				 offset & ~0x3, temp);
}

/*
 * Read 16-bit configuration register
 */
static inline int ax_pcie_cfg_read16(int port, u8 bus, u8 dev, u8 func,
				     u16 offset, u16 *val)
{
	u32 temp;
	u32 shift;
	int ret;

	shift = (offset & 0x2) * 8;

	ret = ax_pcie_cfg_read(port, bus, dev, func,
			       offset & ~0x3, &temp);
	if (ret)
		return ret;

	*val = (u16)(temp >> shift);

	return 0;
}

/*
 * Write 16-bit configuration register
 */
static inline int ax_pcie_cfg_write16(int port, u8 bus, u8 dev, u8 func,
				      u16 offset, u16 val)
{
	u32 temp;
	u32 shift;
	u32 mask;
	int ret;

	shift = (offset & 0x2) * 8;
	mask = 0xffffU << shift;

	ret = ax_pcie_cfg_read(port, bus, dev, func,
			       offset & ~0x3, &temp);
	if (ret)
		return ret;

	temp = (temp & ~mask) | ((u32)val << shift);

	return ax_pcie_cfg_write(port, bus, dev, func,
				 offset & ~0x3, temp);
}

/*
 * Read 32-bit configuration register
 */
static inline int ax_pcie_cfg_read32(int port, u8 bus, u8 dev, u8 func,
				     u16 offset, u32 *val)
{
	return ax_pcie_cfg_read(port, bus, dev, func, offset, val);
}

/*
 * Write 32-bit configuration register
 */
static inline int ax_pcie_cfg_write32(int port, u8 bus, u8 dev, u8 func,
				      u16 offset, u32 val)
{
	return ax_pcie_cfg_write(port, bus, dev, func, offset, val);
}

/*
 * Read 64-bit configuration register
 *
 * PCIe config space is accessed as two 32-bit accesses.
 */
static inline int ax_pcie_cfg_read64(int port, u8 bus, u8 dev, u8 func,
				     u16 offset, u64 *val)
{
	u32 lo;
	u32 hi;
	int ret;

	ret = ax_pcie_cfg_read32(port, bus, dev, func,
				 offset, &lo);
	if (ret)
		return ret;

	ret = ax_pcie_cfg_read32(port, bus, dev, func,
				 offset + 4, &hi);
	if (ret)
		return ret;

	*val = ((u64)hi << 32) | lo;

	return 0;
}

/*
 * Write 64-bit configuration register
 *
 * PCIe config space is accessed as two 32-bit accesses.
 */
static inline int ax_pcie_cfg_write64(int port, u8 bus, u8 dev, u8 func,
				      u16 offset, u64 val)
{
	int ret;

	ret = ax_pcie_cfg_write32(port, bus, dev, func,
				  offset, (u32)val);
	if (ret)
		return ret;

	return ax_pcie_cfg_write32(port, bus, dev, func,
				   offset + 4, (u32)(val >> 32));
}

/*
 * PCIe Memory Space
 */
static inline int ax_pcie_mem_read(u8 port, u64 offset,
				   void *buf, size_t len)
{
	return AX_PCIE_CALL(port, mem_read, offset, buf, len);
}

static inline int ax_pcie_mem_write(u8 port, u64 offset,
				    const void *buf, size_t len)
{
	return AX_PCIE_CALL(port, mem_write, offset, buf, len);
}

/*
 * PCIe Regions
 */
static inline int ax_pcie_get_regions(u8 port,
				      struct ax_pci_region **regions,
				      int *region_cnt)
{
	return AX_PCIE_CALL(port, get_regions, regions, region_cnt);
}

/*
 * PCIe RP MSI / MSI-X
 */
static inline struct ax_pcie_msi *ax_pcie_request_msi_handle(u8 port, 
                                                   interrupt_handler_t *handler, 
                                                   void *arg, 
                                                   u8 nr_vectors)
{
	struct ax_pcie_ctrl *c = ax_pcie_get(port);

	if (!c || !c->desc->drv->ops->request_msi_handle)
		return NULL;

	return c->desc->drv->ops->request_msi_handle(c, handler, arg, nr_vectors);
}

/*
 * Give back the vector group that was programmed into an endpoint as
 * @address / @data (the base entry returned by the request above).
 */
static inline int ax_pcie_release_msi_handle(u8 port, u64 address, u16 data)
{
	return AX_PCIE_CALL(port, release_msi_handle, address, data);
}

/*
 * PCIe EP MSI / MSI-X
 */
static inline int ax_pcie_set_msi(u8 port, uint func_num, uint interrupt)
{
	return AX_PCIE_CALL(port, set_msi, func_num, interrupt);
}

/*
 * EP: open an outbound window for PF @pf to host addresses
 * [@host_addr, @host_addr + @size). @size is a power of two and @host_addr
 * is aligned to it. *@axi_addr returns the AXI address of the window: an
 * access there goes to the host as a memory TLP of PF @pf.
 */
static inline int ax_pcie_ep_outbound(u8 port, u8 pf, u64 host_addr,
				      u64 size, u64 *axi_addr)
{
	return AX_PCIE_CALL(port, ep_outbound, pf, host_addr, size, axi_addr);
}


enum AX_PCIE_ERROR {
    AX_PCIE_ERR_NONE               = 0,

    /* Controller / PHY */
    AX_PCIE_ERR_INIT               = 1,
    AX_PCIE_ERR_RESET              = 2,
    AX_PCIE_ERR_PHY_INIT           = 3,
    AX_PCIE_ERR_PHY_PLL            = 4,
    AX_PCIE_ERR_PHY_STATUS         = 5,

    /* Link */
    AX_PCIE_ERR_LINK_TIMEOUT       = 6,
    AX_PCIE_ERR_LINK_DOWN          = 7,
    AX_PCIE_ERR_LINK_SPEED         = 8,
    AX_PCIE_ERR_LINK_WIDTH         = 9,
    AX_PCIE_ERR_LTSSM              = 10,

    /* Configuration / Enumeration */
    AX_PCIE_ERR_CFG_READ           = 11,
    AX_PCIE_ERR_CFG_WRITE          = 12,
    AX_PCIE_ERR_VENDOR_ID          = 13,
    AX_PCIE_ERR_DEVICE_ID          = 14,
    AX_PCIE_ERR_CLASS_CODE         = 15,
    AX_PCIE_ERR_ENUM               = 16,
    AX_PCIE_ERR_CAPABILITY         = 17,

    /* BAR / Memory */
    AX_PCIE_ERR_BAR_SIZE           = 18,
    AX_PCIE_ERR_BAR_TYPE           = 19,
    AX_PCIE_ERR_BAR_ASSIGN         = 20,
    AX_PCIE_ERR_BAR_ACCESS         = 21,
    AX_PCIE_ERR_MEM_READ           = 22,
    AX_PCIE_ERR_MEM_WRITE          = 23,
    AX_PCIE_ERR_DATA_MISMATCH      = 24,
    AX_PCIE_ERR_TIMEOUT            = 25,

    /* Protocol */
    AX_PCIE_ERR_COMPLETION         = 26,
    AX_PCIE_ERR_COMPLETION_ABORT   = 27,
    AX_PCIE_ERR_UNSUPPORTED_REQ    = 28,
    AX_PCIE_ERR_MALFORMED_TLP      = 29,
    AX_PCIE_ERR_POISONED_TLP       = 30,
    AX_PCIE_ERR_ECRC               = 31,
    AX_PCIE_ERR_AER                = 32,
    AX_PCIE_ERR_MSI                = 33,

    /* Loopback / DMA */
    AX_PCIE_ERR_LOOPBACK           = 34,
    AX_PCIE_ERR_DMA                = 35,
    AX_PCIE_ERR_DMA_TIMEOUT        = 36,
    AX_PCIE_ERR_DMA_MISMATCH       = 37,

    /* Generic */
    AX_PCIE_ERR_INVALID_PARAM      = 38,
};

/*
 * HAL ops return 0 on success or a negative AX_PCIE_ERROR code
 * (-AX_PCIE_ERR_x). ax_pcie_find_cap() returns the (positive) capability
 * offset on success. The wrappers above return -ENOSYS when the op is
 * not provided; -EINTR means a CLI loop was aborted with Ctrl+C.
 */
static inline const char *ax_pcie_err_str(int err)
{
	switch (err < 0 ? -err : err) {
	case AX_PCIE_ERR_NONE:			return "OK";
	case AX_PCIE_ERR_INIT:			return "init failed";
	case AX_PCIE_ERR_RESET:			return "reset failed";
	case AX_PCIE_ERR_PHY_INIT:		return "PHY init failed";
	case AX_PCIE_ERR_PHY_PLL:		return "PHY PLL not locked";
	case AX_PCIE_ERR_PHY_STATUS:		return "PHY status error";
	case AX_PCIE_ERR_LINK_TIMEOUT:		return "link timeout";
	case AX_PCIE_ERR_LINK_DOWN:		return "link down";
	case AX_PCIE_ERR_LINK_SPEED:		return "link speed mismatch";
	case AX_PCIE_ERR_LINK_WIDTH:		return "link width mismatch";
	case AX_PCIE_ERR_LTSSM:			return "LTSSM error";
	case AX_PCIE_ERR_CFG_READ:		return "config read failed";
	case AX_PCIE_ERR_CFG_WRITE:		return "config write failed";
	case AX_PCIE_ERR_VENDOR_ID:		return "bad vendor ID";
	case AX_PCIE_ERR_DEVICE_ID:		return "bad device ID";
	case AX_PCIE_ERR_CLASS_CODE:		return "bad class code";
	case AX_PCIE_ERR_ENUM:			return "enumeration failed";
	case AX_PCIE_ERR_CAPABILITY:		return "capability not found";
	case AX_PCIE_ERR_BAR_SIZE:		return "BAR size/space error";
	case AX_PCIE_ERR_BAR_TYPE:		return "unsupported BAR/header type";
	case AX_PCIE_ERR_BAR_ASSIGN:		return "BAR assign failed";
	case AX_PCIE_ERR_BAR_ACCESS:		return "BAR/window access error";
	case AX_PCIE_ERR_MEM_READ:		return "memory read failed";
	case AX_PCIE_ERR_MEM_WRITE:		return "memory write failed";
	case AX_PCIE_ERR_DATA_MISMATCH:		return "data mismatch";
	case AX_PCIE_ERR_TIMEOUT:		return "timeout";
	case AX_PCIE_ERR_COMPLETION:		return "completion error";
	case AX_PCIE_ERR_COMPLETION_ABORT:	return "completion abort";
	case AX_PCIE_ERR_UNSUPPORTED_REQ:	return "unsupported request";
	case AX_PCIE_ERR_MALFORMED_TLP:		return "malformed TLP";
	case AX_PCIE_ERR_POISONED_TLP:		return "poisoned TLP";
	case AX_PCIE_ERR_ECRC:			return "ECRC error";
	case AX_PCIE_ERR_AER:			return "AER error";
	case AX_PCIE_ERR_MSI:			return "MSI error";
	case AX_PCIE_ERR_LOOPBACK:		return "loopback error";
	case AX_PCIE_ERR_DMA:			return "DMA error";
	case AX_PCIE_ERR_DMA_TIMEOUT:		return "DMA timeout";
	case AX_PCIE_ERR_DMA_MISMATCH:		return "DMA data mismatch";
	case AX_PCIE_ERR_INVALID_PARAM:		return "invalid parameter";
	default:
		switch (err) {
		case -ENOSYS:	return "not supported";
		case -EINTR:	return "aborted";
		default:	return "unknown error";
		}
	}
}

#endif /* __PCIE_H */

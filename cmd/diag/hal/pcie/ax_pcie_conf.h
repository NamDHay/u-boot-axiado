/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy namhuyngn03@gmail.com
 */

#ifndef __PCIE_CONF_H
#define __PCIE_CONF_H

#include <linux/types.h>
#include <linux/bitops.h>
#include <pci.h>

#define PCIE_EP_READY_TIMEOUT_MS    100
#define PCIE_RETRAIN_TIMEOUT_MS     1000
#define PCI_MAX_PCI_DEVICES	32
#define PCI_MAX_PCI_FUNCTIONS	8
#define PCI_NUM_INTX	4

enum pci_interrupt_pin {
	PCI_INTERRUPT_UNKNOWN,
	PCI_INTERRUPT_INTA,
	PCI_INTERRUPT_INTB,
	PCI_INTERRUPT_INTC,
	PCI_INTERRUPT_INTD,
};

enum pci_ep_irq_type {
	PCI_EP_IRQ_UNKNOWN,
	PCI_EP_IRQ_LEGACY,
	PCI_EP_IRQ_MSI,
	PCI_EP_IRQ_MSIX,
};

/*
 * PCI Configuration Space
 */
#define PCI_CFG_VENDOR_ID              0x00
#define PCI_CFG_DEVICE_ID              0x02
#define PCI_CFG_COMMAND                0x04
#define PCI_CFG_STATUS                 0x06
#define PCI_CFG_REVISION_ID            0x08
#define PCI_CFG_PROG_IF                0x09
#define PCI_CFG_SUBCLASS               0x0a
#define PCI_CFG_CLASS_CODE             0x0b
#define PCI_CFG_CACHE_LINE_SIZE        0x0c
#define PCI_CFG_LATENCY_TIMER          0x0d
#define PCI_CFG_HEADER_TYPE            0x0e
#define PCI_CFG_BIST                   0x0f

#define PCI_CFG_BAR0                   0x10
#define PCI_CFG_BAR1                   0x14
#define PCI_CFG_BAR2                   0x18
#define PCI_CFG_BAR3                   0x1c
#define PCI_CFG_BAR4                   0x20
#define PCI_CFG_BAR5                   0x24

#define PCI_CFG_CARDBUS_CIS            0x28
#define PCI_CFG_SUBSYS_VENDOR_ID       0x2c
#define PCI_CFG_SUBSYS_ID               0x2e
#define PCI_CFG_EXP_ROM                0x30
#define PCI_CFG_EXP_ROM_BRIDGE         0x38
#define PCI_EXP_ROM_ADDR_MASK          0xfffff800
#define PCI_EXP_ROM_ENABLE             0x00000001
#define PCI_CFG_CAP_PTR                0x34
#define PCI_CFG_MEM_BASE_LIMIT         0x20   /* Type-1: mem base [15:0], mem limit [31:16] */
#define PCI_CFG_INT_LINE               0x3c
#define PCI_CFG_INT_PIN                0x3d
#define PCI_CFG_MIN_GNT                0x3e
#define PCI_CFG_MAX_LAT                0x3f

/*
 * Header Type
 */
#define PCI_HEADER_TYPE_MASK           0x7f
#define PCI_HEADER_TYPE_MULTI_FUNC     BIT(7)

/*
 * Command Register
 */
#define PCI_COMMAND_INTX_DISABLE       BIT(10)

/*
 * PCI_COMMAND_*, PCI_STATUS_*, PCI_HEADER_TYPE_{NORMAL,BRIDGE,CARDBUS},
 * PCI_PM_*, PCI_EXP_*, PCI_EXT_CAP_ID_* ... that are not defined here come
 * from <pci.h>.
 */

/*
 * BAR
 */
#define PCI_BAR_IO                     BIT(0)
#define PCI_BAR_MEM_TYPE_MASK          (BIT(1) | BIT(2))
#define PCI_BAR_MEM_TYPE_32            0x0
#define PCI_BAR_MEM_TYPE_64            BIT(2)
#define PCI_BAR_PREFETCH               BIT(3)
#define PCI_BAR_ADDR_MASK              0xfffffff0
#define PCI_BAR_IO_ADDR_MASK           0xfffffffc

/*
 * Standard Capability header
 *
 * +0x00 Capability ID
 * +0x01 Next Capability Pointer
 */
#define PCI_CAP_ID                     0x00
#define PCI_CAP_NEXT                   0x01

#define PCI_CAP_ID_PM                  0x01
#define PCI_CAP_ID_MSI                 0x05
#define PCI_CAP_ID_PCIE                0x10
#define PCI_CAP_ID_MSIX                0x11

/*
 * PCI Power Management Capability
 */
#define PCI_PM_CAP                     0x02
#define PCI_PM_STATUS                  0x06

#define PCI_PM_CAP_VERSION_MASK        0x0007
#define PCI_PM_CAP_PME_SUPPORT_MASK    0xf800

#define PCI_PM_CTRL_STATE_MASK         0x0003
#define PCI_PM_CTRL_NO_SOFT_RESET      BIT(3)

/*
 * MSI Capability
 */
#define PCI_MSI_CTRL                   0x02
#define PCI_MSI_ADDR_LO                0x04
#define PCI_MSI_ADDR_HI                0x08

#define PCI_MSI_CTRL_ENABLE            BIT(0)
#define PCI_MSI_CTRL_MMC_MASK          0x000e
#define PCI_MSI_FLAGS_MMC_SHIFT        1
#define PCI_MSI_CTRL_MME_MASK          0x0070
#define PCI_MSI_FLAGS_MME_SHIFT        4
#define PCI_MSI_CTRL_64BIT             BIT(7)
#define PCI_MSI_CTRL_PER_VECTOR_MASK   BIT(8)

/*
 * MSI-X Capability
 */
#define PCI_MSIX_CTRL                  0x02
#define PCI_MSIX_TABLE                 0x04
#define PCI_MSIX_PBA                   0x08

#define PCI_MSIX_CTRL_TABLE_SIZE_MASK  0x07ff
#define PCI_MSIX_CTRL_FUNCTION_MASK    BIT(14)
#define PCI_MSIX_CTRL_ENABLE           BIT(15)

#define PCI_MSIX_BIR_MASK              0x7
#define PCI_MSIX_OFFSET_MASK           0xfffffff8

/* MSI-X vector table entry, in BAR memory space (16 bytes each) */
#define PCI_MSIX_ENTRY_SIZE            16
#define PCI_MSIX_ENTRY_LOWER_ADDR      0x0
#define PCI_MSIX_ENTRY_UPPER_ADDR      0x4
#define PCI_MSIX_ENTRY_DATA            0x8
#define PCI_MSIX_ENTRY_VECTOR_CTRL     0xc
#define PCI_MSIX_ENTRY_CTRL_MASKBIT    BIT(0)

/*
 * PCI Express Capability
 *
 * Capability base + offset
 */
#define PCI_EXP_CAP                    0x02
#define PCI_EXP_DEVSTA                 0x0a
#define PCI_EXP_SLT_CAP                0x14
#define PCI_EXP_SLT_CTL                0x18
#define PCI_EXP_SLT_STA                0x1a
#define PCI_EXP_RTSTA                  0x20
#define PCI_EXP_LNKSTA2                0x32

/*
 * PCI Express Capability register
 */
#define PCI_EXP_CAP_VERSION_MASK       0x000f
#define PCI_EXP_CAP_TYPE_MASK          0x00f0
#define PCI_EXP_CAP_TYPE_SHIFT         4

#define PCI_EXP_TYPE_ENDPOINT          0x0
#define PCI_EXP_TYPE_LEGACY_ENDPOINT   0x1
#define PCI_EXP_TYPE_ROOT_PORT         0x4
#define PCI_EXP_TYPE_UPSTREAM_PORT      0x5
#define PCI_EXP_TYPE_DOWNSTREAM_PORT    0x6
#define PCI_EXP_TYPE_RC_ENDPOINT        0x9
#define PCI_EXP_TYPE_RC_EVENT_COLLECTOR 0xa

/*
 * Device Capability
 */
#define PCI_EXP_DEVCAP_MPS_MASK        0x00000007

#define PCI_EXP_DEVCAP_PHANTOM_MASK    0x00000018
#define PCI_EXP_DEVCAP_PHANTOM_SHIFT   3

#define PCI_EXP_DEVCAP_EXT_TAG         BIT(5)

#define PCI_EXP_DEVCAP_L0S_MASK        0x000001c0
#define PCI_EXP_DEVCAP_L0S_SHIFT       6

#define PCI_EXP_DEVCAP_L1_MASK         0x00000e00
#define PCI_EXP_DEVCAP_L1_SHIFT        9

#define PCI_EXP_DEVCAP_ATN_BUT         BIT(10)
#define PCI_EXP_DEVCAP_ATN_IND         BIT(11)
#define PCI_EXP_DEVCAP_PWR_IND         BIT(12)

/*
 * Device Control
 */
#define PCI_EXP_DEVCTL_CERE            BIT(0)
#define PCI_EXP_DEVCTL_NFERE           BIT(1)
#define PCI_EXP_DEVCTL_FERE            BIT(2)
#define PCI_EXP_DEVCTL_URRE            BIT(3)
#define PCI_EXP_DEVCTL_RELAX           BIT(4)

#define PCI_EXP_DEVCTL_MPS_MASK        0x00e0
#define PCI_EXP_DEVCTL_MPS_SHIFT       5

#define PCI_EXP_DEVCTL_EXT_TAG         BIT(8)

#define PCI_EXP_DEVCTL_PHANTOM_MASK    0x0e00
#define PCI_EXP_DEVCTL_PHANTOM_SHIFT   9

#define PCI_EXP_DEVCTL_AUX_PME         BIT(10)
#define PCI_EXP_DEVCTL_NOSNOOP         BIT(11)

#define PCI_EXP_DEVCTL_READRQ_MASK     0x7000
#define PCI_EXP_DEVCTL_READRQ_SHIFT    12

/*
 * Device Status
 */
#define PCI_EXP_DEVSTA_CED             BIT(0)
#define PCI_EXP_DEVSTA_NFED            BIT(1)
#define PCI_EXP_DEVSTA_FED             BIT(2)
#define PCI_EXP_DEVSTA_URD             BIT(3)
#define PCI_EXP_DEVSTA_AUXPD           BIT(4)
#define PCI_EXP_DEVSTA_TRPND           BIT(5)

/*
 * Link Capability
 */
#define PCI_EXP_LNKCAP_SPEED_MASK      0x0000000f

#define PCI_EXP_LNKCAP_WIDTH_MASK      0x000003f0
#define PCI_EXP_LNKCAP_WIDTH_SHIFT     4

#define PCI_EXP_LNKCAP_ASPM_MASK       0x00000c00

#define PCI_EXP_LNKCAP_L0S_MASK        0x00007000
#define PCI_EXP_LNKCAP_L0S_SHIFT       12

#define PCI_EXP_LNKCAP_L1_MASK         0x00038000
#define PCI_EXP_LNKCAP_L1_SHIFT        15

#define PCI_EXP_LNKCAP_CLOCK_PM        BIT(18)
#define PCI_EXP_LNKCAP_SURPRISE_DOWN    BIT(19)
#define PCI_EXP_LNKCAP_DLL_ACTIVE      BIT(20)

/*
 * Link Control
 */
#define PCI_EXP_LNKCTL_ASPM_MASK       0x0003
#define PCI_EXP_LNKCTL_RCB             BIT(3)
#define PCI_EXP_LNKCTL_LINK_DISABLE    BIT(4)
#define PCI_EXP_LNKCTL_RETRAIN         BIT(5)
#define PCI_EXP_LNKCTL_COMMON_CLK      BIT(6)
#define PCI_EXP_LNKCTL_EXT_SYNC        BIT(7)
#define PCI_EXP_LNKCTL_CLK_PM          BIT(8)
#define PCI_EXP_LNKCTL_HAWD            BIT(9)
#define PCI_EXP_LNKCTL_BWM_INT         BIT(10)
#define PCI_EXP_LNKCTL_AUT_BW_INT      BIT(11)

/*
 * Link Status
 */
#define PCI_EXP_LNKSTA_SPEED_MASK      0x000f

#define PCI_EXP_LNKSTA_WIDTH_MASK      0x03f0
#define PCI_EXP_LNKSTA_WIDTH_SHIFT     4

#define PCI_EXP_LNKSTA_TRAINING        BIT(11)
#define PCI_EXP_LNKSTA_CLOCK_PM        BIT(12)
#define PCI_EXP_LNKSTA_DLL_ACTIVE      BIT(13)
#define PCI_EXP_LNKSTA_BWM_STATUS      BIT(14)
#define PCI_EXP_LNKSTA_AUT_BW_STATUS   BIT(15)

/*
 * Slot Capability
 */
#define PCI_EXP_SLT_CAP_NUM_MASK       0x0000001f
#define PCI_EXP_SLT_CAP_ATT_BUTTON     BIT(6)
#define PCI_EXP_SLT_CAP_PWR_CTRL       BIT(7)
#define PCI_EXP_SLT_CAP_MRL_SENSOR     BIT(8)
#define PCI_EXP_SLT_CAP_PRES_DETECT    BIT(9)
#define PCI_EXP_SLT_CAP_PWR_LIMIT      0x00007c00
#define PCI_EXP_SLT_CAP_PWR_LIMIT_SHIFT 10
#define PCI_EXP_SLT_CAP_NO_CMD_CPL     BIT(18)
#define PCI_EXP_SLT_CAP_PHYSICAL       BIT(19)
#define PCI_EXP_SLT_CAP_ATT_IND        0x000c0000
#define PCI_EXP_SLT_CAP_PWR_IND        0x00300000

/*
 * Slot Control
 */
#define PCI_EXP_SLT_CTL_ABP_ENABLE     BIT(0)
#define PCI_EXP_SLT_CTL_PFD_ENABLE     BIT(1)
#define PCI_EXP_SLT_CTL_MRLCE_ENABLE   BIT(2)
#define PCI_EXP_SLT_CTL_PDC_ENABLE     BIT(3)
#define PCI_EXP_SLT_CTL_CCIE_ENABLE    BIT(4)
#define PCI_EXP_SLT_CTL_HPIE_ENABLE    BIT(5)
#define PCI_EXP_SLT_CTL_AIC            0x00c0
#define PCI_EXP_SLT_CTL_PWR_LIMIT      0x1f00
#define PCI_EXP_SLT_CTL_PWR_LIMIT_SHIFT 7
#define PCI_EXP_SLT_CTL_ATT_IND        0x0300
#define PCI_EXP_SLT_CTL_PWR_IND        0x0c00

/*
 * Slot Status
 */
#define PCI_EXP_SLT_STA_ABP            BIT(0)
#define PCI_EXP_SLT_STA_PFD            BIT(1)
#define PCI_EXP_SLT_STA_MRLSC          BIT(2)
#define PCI_EXP_SLT_STA_PDC            BIT(3)
#define PCI_EXP_SLT_STA_CCI            BIT(4)
#define PCI_EXP_SLT_STA_MRL            BIT(5)
#define PCI_EXP_SLT_STA_PDS            BIT(6)
#define PCI_EXP_SLT_STA_EIS            BIT(7)
#define PCI_EXP_SLT_STA_DLLSC          BIT(8)

/*
 * Root Control
 */
#define PCI_EXP_RTCTL_SECEE            BIT(0)
#define PCI_EXP_RTCTL_SENFEE           BIT(1)
#define PCI_EXP_RTCTL_SEFEE            BIT(2)
#define PCI_EXP_RTCTL_PMEIE            BIT(3)
#define PCI_EXP_RTCTL_CRSVIS           BIT(4)

/*
 * Root Status
 */
#define PCI_EXP_RTSTA_PME_REQ_ID_MASK  0x0000ffff
#define PCI_EXP_RTSTA_PME_STATUS       BIT(16)
#define PCI_EXP_RTSTA_PME_PENDING      BIT(17)

/*
 * PCI Express Link Capability 2
 */
#define PCI_EXP_LNKCAP2_SPEED_MASK     0x0000007f

/*
 * PCI Express Link Control 2
 */
#define PCI_EXP_LNKCTL2_SPEED_MASK     0x000f
#define PCI_EXP_LNKCTL2_ENTER_COMP     BIT(4)
#define PCI_EXP_LNKCTL2_HW_AUT_SPEED   BIT(5)
#define PCI_EXP_LNKCTL2_DEEMPHASIS     BIT(6)
#define PCI_EXP_LNKCTL2_TX_MARGIN      0x0380
#define PCI_EXP_LNKCTL2_HASD           BIT(9)
#define PCI_EXP_LNKCTL2_COMPLIANCE     BIT(4)

/*
 * PCI Express Extended Capability
 *
 * Header:
 *   bits 15:0   Capability ID
 *   bits 19:16  Capability Version
 *   bits 31:20  Next Capability Offset
 */
#define PCI_EXT_CAP_ID_MASK            0x0000ffff
#define PCI_EXT_CAP_VER_MASK           0x000f0000
#define PCI_EXT_CAP_VER_SHIFT          16
#define PCI_EXT_CAP_NEXT_MASK          0xfff00000
#define PCI_EXT_CAP_NEXT_SHIFT         20

#define PCI_EXT_CAP_ID_AER             0x0001
#define PCI_EXT_CAP_ID_RBER            0x0007
#define PCI_EXT_CAP_ID_VC2             0x0009
#define PCI_EXT_CAP_ID_DVSEC           0x0023
#define PCI_EXT_CAP_ID_VF_REBAR        0x0024
#define PCI_EXT_CAP_ID_DLF             0x0025
#define PCI_EXT_CAP_ID_PL_16GT         0x0026
#define PCI_EXT_CAP_ID_NPEM            0x0029
#define PCI_EXT_CAP_ID_PL_32GT         0x002A
#define PCI_EXT_CAP_ID_DOE             0x002E
#define PCI_EXT_CAP_ID_DEV3            0x002F
#define PCI_EXT_CAP_ID_IDE             0x0030
#define PCI_EXT_CAP_ID_PL_64GT         0x0031

/*
 * Data Link Feature Extended Capability (ID 0x25)
 *   +0x04 DLF Capabilities: bit 0 Local Scaled Flow Control Supported,
 *                           bit 31 Data Link Feature Exchange Enable
 *   +0x08 DLF Status:       bit 31 Remote Data Link Feature Valid
 */
#define AX_PCI_DLF_CAP                 0x04
#define AX_PCI_DLF_EXCHANGE_ENABLE     0x80000000

/*
 * AER Extended Capability
 */
#define PCI_AER_CAP_HEADER             0x00
#define PCI_AER_UNCORR_STATUS          0x04
#define PCI_AER_UNCORR_MASK            0x08
#define PCI_AER_UNCORR_SEVERITY        0x0c
#define PCI_AER_CORR_STATUS            0x10
#define PCI_AER_CORR_MASK              0x14
#define PCI_AER_CAP_CONTROL            0x18
#define PCI_AER_HEADER_LOG             0x1c
#define PCI_AER_HEADER_LOG_DW0         0x1c
#define PCI_AER_HEADER_LOG_DW1         0x20
#define PCI_AER_HEADER_LOG_DW2         0x24
#define PCI_AER_HEADER_LOG_DW3         0x28
#define PCI_AER_ROOT_ERR_CMD           0x2c
#define PCI_AER_ROOT_ERR_STATUS        0x30
#define PCI_AER_ROOT_ERR_SRC           0x34
#define PCI_AER_TLP_PREFIX_LOG         0x38
#define PCI_AER_TLP_PREFIX_LOG_DW0     0x38
#define PCI_AER_TLP_PREFIX_LOG_DW1     0x3c
#define PCI_AER_TLP_PREFIX_LOG_DW2     0x40
#define PCI_AER_TLP_PREFIX_LOG_DW3     0x44

/*
 * ACS Extended Capability
 */
#define PCI_ACS_CAP                    0x04
#define PCI_ACS_CTRL                   0x06
#define PCI_ACS_STATUS                 0x08

/*
 * SR-IOV Extended Capability
 */
#define PCI_SRIOV_CAP                  0x04
#define PCI_SRIOV_CTRL                 0x08
#define PCI_SRIOV_STATUS               0x0a
#define PCI_SRIOV_INITIAL_VF           0x0c
#define PCI_SRIOV_TOTAL_VF             0x0e
#define PCI_SRIOV_NUM_VF               0x10
#define PCI_SRIOV_FUNC_DEP_LINK        0x12
#define PCI_SRIOV_FIRST_VF             0x14
#define PCI_SRIOV_VF_DID               0x1a
#define PCI_SRIOV_SUP_PAGE_SIZE        0x1c
#define PCI_SRIOV_SYS_PAGE_SIZE        0x20
#define PCI_SRIOV_BAR0                 0x24
#define PCI_SRIOV_BAR1                 0x28
#define PCI_SRIOV_BAR2                 0x2c
#define PCI_SRIOV_BAR3                 0x30
#define PCI_SRIOV_BAR4                 0x34
#define PCI_SRIOV_BAR5                 0x38

/*
 * PCI memory pool handed out to endpoint BARs.
 *
 * PCI address 0 is deliberately NOT used: a BAR that reads back 0 is
 * indistinguishable from an unassigned BAR.  The pool must live inside the
 * outbound (AXI -> PCIe) memory window, atr[0], of axiado_pcie.c.
 */
#define AX_PCIE_BAR_BASE               0x500000000ULL
#define AX_PCIE_BAR_SIZE               0x10000000ULL

/*
 * Wait until a function answers config reads (not 0xffff / CRS 0x0001).
 * NVMe SSDs can take hundreds of ms after link-up before they answer.
 */
int ax_pcie_wait_device_ready(int port, u8 bus, u8 dev, u8 func,
                              u32 timeout_ms);

int ax_pcie_find_cap(u8 port, u8 bus, u8 dev, u8 func,
                          int cap_type, u16 cap_id);

int ax_pcie_init_ep_bars(int port, u8 bus, u8 dev, u8 func);
void ax_pcie_reset_bar_pool(int port);

struct ax_pcie_bar;
int ax_pcie_get_ep_bar(int port, u8 bus, u8 dev, u8 func, int index,
		       struct ax_pcie_bar *bar);

int ax_pcie_init_vf_bars(int port, u8 bus, u8 dev, u8 func);
int ax_pcie_get_vf_bar(int port, u8 bus, u8 dev, u8 func, int index,
		       struct ax_pcie_bar *bar);

struct ax_pcie_exp_rom {
	u32 addr;	/* bus address, 0 if not assigned */
	u32 size;	/* 0 if the function has no expansion ROM */
	bool enabled;
};
int ax_pcie_get_exp_rom(int port, u8 bus, u8 dev, u8 func,
			struct ax_pcie_exp_rom *rom);

void ax_pcie_print_header(int port, u8 bus, u8 dev, u8 func);
void ax_pcie_print_capabilities(int port, u8 bus, u8 dev, u8 func);

void ax_pcie_print_capability(int port,
				     u8 bus, u8 dev, u8 func,
				     u8 offset);

void ax_pcie_print_pcie_cap(int port,
				   u8 bus, u8 dev, u8 func,
				   u16 offset);

void ax_pcie_print_msi_cap(int port,
				  u8 bus, u8 dev, u8 func,
				  u16 offset);

void ax_pcie_print_msix_cap(int port,
				   u8 bus, u8 dev, u8 func,
				   u16 offset);

void ax_pcie_print_pm_cap(int port,
				 u8 bus, u8 dev, u8 func,
				 u16 offset);

int ax_pcie_ep_enable_aer(int port, u8 bus, u8 dev, u8 func);

int ax_pcie_ep_program_msi(int port,
			   u8 bus, u8 dev, u8 func,
               struct ax_pcie_msi *msi);

int ax_pcie_ep_enable_msi(int port,
			  u8 bus, u8 dev, u8 func);

int ax_pcie_ep_release_msi(int port, u8 bus, u8 dev, u8 func);

int ax_pcie_ep_disable_msi(int port,
			   u8 bus, u8 dev, u8 func);

int ax_pcie_ep_msi_status(int port,
				 u8 bus, u8 dev, u8 func);

int ax_pcie_ep_enable_msix(int port,
			    u8 bus, u8 dev, u8 func);

/* Programs MSI-X table entry 0 (one vector; msi->nr_vectors is ignored) */
int ax_pcie_ep_program_msix(int port, u8 bus, u8 dev, u8 func,
			     struct ax_pcie_msi *msi);

/*
 * Retrain the link above a function. Sets Retrain Link in the Link Control
 * register of the given port (normally the root port, 0.0.0), then waits for
 * Link Training to clear and Data Link Layer Link Active to be set.
 * *speed / *width (optional) return the Link Status after the retrain.
 * Returns -AX_PCIE_ERR_LINK_TIMEOUT or -AX_PCIE_ERR_LINK_DOWN on failure.
 */
int ax_pcie_retrain_link(int port, u8 bus, u8 dev, u8 func, u32 timeout_ms,
			 u32 *speed, u32 *width);

/* Enable the Data Link Feature exchange of one function (ax_pcie.c) */
int ax_pcie_enable_datalink_feature(int port, u8 bus, u8 dev, u8 func);

#endif /* __PCIE_CONF_H */

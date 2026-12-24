// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 */

#include <dm.h>
#include <asm/io.h>
#include <linux/delay.h>
#include <linux/iopoll.h>
#include <linux/bitmap.h>

#include "ax_diag.h"
#include "ax_net.h"
#include "axiado_hcp.h"
#include "shim_mac.h"
#include "shim_common.h"
#include "shim_platform.h"
#include "shim_eip_config.h"

/* RXAUI Timeout Configuration */
#define RXAUI_POLL_TIMEOUT_US 500000 /* 500ms total timeout */
#define RXAUI_POLL_INTERVAL_US 2000 /* 2ms sleep interval */

#define PHY_AUTONEGOTIATE_TIMEOUT 5000

/* RXAUI register offsets */
#define RXAUI_REG_EEE_CTRL 0x0e4c
#define RXAUI_REG_MODE_CTRL 0x0e00
#define RXAUI_REG_STATUS 0x0fd8

/* RXAUI configuration values */
#define RXAUI_EEE_CTRL_VALUE 0x000000f8
#define RXAUI_MODE_DUNE_VALUE 0x00000002                //Marvell Mode PHY | LPIDLE feature disable
#define RXAUI_MODE_DUNE_EXPECTED 0x00000003

bool mac_is_enabled(int mac_idx)
{
    u32 reg_rev, exp_rev;
    u32 mac_base;
    struct mac_phy *mac_cfg;

    if (mac_idx < 0 || mac_idx >= MAX_MAC_CNT)
        return false;

    mac_cfg = &hcp->mac_cfg[mac_idx];

    /* Determine expected revision based on MAC type */
    if (mac_idx == 0)
        exp_rev = MAC_XG_REVISION_VAL; /* XGMII MAC */
    else
        exp_rev = MAC_1G_REVISION_VAL; /* GMII MACs */

    mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    reg_rev = shim_read_word(mac_base + R_REVISION);

    if (reg_rev != exp_rev) {
        printf(
                "MAC-%d: Revision mismatch (Read: 0x%x, Exp: 0x%x)\n",
                mac_idx, reg_rev, exp_rev);
        return false;
    }
    printf("MAC-%d: Revision 0x%x\n",
            mac_idx, reg_rev);

    return true;
}

/* Port(SGMII/RXAUI) soft reset is bit 4 of the XGMII/GMII port control register (shim + idx * 4) */
static void mac_reset_port(int mac_idx)
{
    u32 mac_base = mac_idx * GMII_PORT_CONTROL_OFFSET;
    u32 gmii_port_ctrl;
    gmii_port_ctrl = shim_read_word(mac_base);
    gmii_port_ctrl |= SGMII_RST_BIT; //Set bit 4 (SGMII Reset)
    shim_write_word(mac_base, gmii_port_ctrl);

    mdelay(10);

    gmii_port_ctrl = shim_read_word(mac_base);
    gmii_port_ctrl &= ~SGMII_RST_BIT; //Clear bit 4 (SGMII Reset)
    shim_write_word(mac_base, gmii_port_ctrl);

    mdelay(10);
}

static int shim_wait_phy_linkup(u8 mac_idx) 
{
    u32 sgmii_csr_base = SGMII_BASE + 0x120 + ((mac_idx - 1) * SGMII_CSR_OFFSET);
    u32 sgmii_mon_base = SGMII_BASE + 0x130 + ((mac_idx - 1) * SGMII_CSR_OFFSET);
    u32 count = PHY_AUTONEGOTIATE_TIMEOUT;
    u32 regval;
    u32 regval1;

    /* Wait internal PHY linkup */
    printf("Waiting internal PHY linkup ");
    do {
        regval = shim_read_word(sgmii_csr_base);
        regval1 = shim_read_word(sgmii_mon_base);
        printf(".");
        mdelay(100);
    } while ((!(regval & BIT(SYNC_STATUS)) ||
                !(regval & BIT(AUTO_NEG_COMPLETE))) &&
            (!(regval1 & BIT(MON_SYNC_STATUS)) ||
             !(regval1 & BIT(MON_AUTO_NEG_COMPLETE))) &&
            (count-=100));
    printf("\n");

    if (count <= 0) {
        return -ENETDOWN;
    }

    return 0;
}

static void xgmii_fast_sim(int mac_idx)
{
   u32 xgmii_base; 
   u32 val;
   if (mac_idx > 0)
       return;

   xgmii_base = RXAUI_BASE;

   	// Release SerDes APB reset
	/* Configure registers for fast simulation */
	// Program common pstate change.
    shim_write_phy_word(xgmii_base + 0x1540, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x1544, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x1548, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x154c, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x1550, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x1554, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x1558, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x155c, 0x3feffbfe);
	shim_write_phy_word(xgmii_base + 0x1560, 0x3feffbfe);

	// Program Tx detect Rx for Lane 0
	shim_write_phy_word(xgmii_base + 0x070c,0x00800000);
	shim_write_phy_word(xgmii_base + 0x0710,0x00a00090);

	// Program pstate change for Lane 0
	shim_write_phy_word(xgmii_base + 0x0b28, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b2c, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b30, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b34, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b38, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b3c, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b40, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b44, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x0b48, 0x3fffffff);

	// Program Rx EQ fast simulation for Lane 0.
	shim_write_phy_word(xgmii_base + 0x0664, 0x90000000);
	shim_write_phy_word(xgmii_base + 0x08c0, 0x00cc0063);
	shim_write_phy_word(xgmii_base + 0x0a90, 0x40008800);
	shim_write_phy_word(xgmii_base + 0x08d4, 0x00200001);
	shim_write_phy_word(xgmii_base + 0x08e4, 0x00200001);
	shim_write_phy_word(xgmii_base + 0x2410, 0x00108310);

	// Program Tx detect Rx for Lane 1.
	shim_write_phy_word(xgmii_base + 0x470c, 0x00800000);
	shim_write_phy_word(xgmii_base + 0x4710, 0x00a00090);

	// Program pstate change for Lane 1.
	shim_write_phy_word(xgmii_base + 0x4b28, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b2c, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b30, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b34, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b38, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b3c, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b40, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b44, 0x3fffffff);
	shim_write_phy_word(xgmii_base + 0x4b48, 0x3fffffff);

	// Program Rx EQ fast simulation for Lane 1.
	shim_write_phy_word(xgmii_base + 0x4664, 0x90000000);
	shim_write_phy_word(xgmii_base + 0x48c0, 0x00cc0063);
	shim_write_phy_word(xgmii_base + 0x4a90, 0x40008800);
	shim_write_phy_word(xgmii_base + 0x48d4, 0x00200001);
	shim_write_phy_word(xgmii_base + 0x48e4, 0x00200001);
	shim_write_phy_word(xgmii_base + 0x6410, 0x00108310);

	// Program bypass rcomp.
	shim_write_phy_word(xgmii_base + 0x1488, 0x3c083089);
	shim_write_phy_word(xgmii_base + 0x1428, 0x501f80c0);
	shim_write_phy_word(xgmii_base + 0x142c, 0x20000001);

	// Program bypass offset.
	shim_write_phy_word(xgmii_base + 0x0b24, 0x00000000);
	shim_write_phy_word(xgmii_base + 0x0a60, 0x00100400);
	shim_write_phy_word(xgmii_base + 0x0428, 0x0a1083e8);
	shim_write_phy_word(xgmii_base + 0x4b24, 0x00000000);
	shim_write_phy_word(xgmii_base + 0x4a60, 0x00100400);
	shim_write_phy_word(xgmii_base + 0x4428, 0x0a1083e8);
	shim_write_phy_word(xgmii_base + 0x107c, 0x120010fa);
    shim_write_phy_word(xgmii_base + 0x1048, 0x000d0800);
    shim_write_phy_word(xgmii_base + 0x109c, 0x0060c533);

    val = rxaui_read_phy_word(0x808c);
    val |= BIT(1);
    rxaui_write_phy_word(0x808c, val);              //bit1=0 for Dune mode; bit1=1 for Marvell mode

    val = rxaui_read_phy_word(0x8080);
    val |= BIT(15);
    rxaui_write_phy_word(0x8080, val);              //bit15 to initiate vendor soft-reset and wait for the hardware toclear the value for the bit[15].
}

/**
 * rxaui_init_10g - Initialize RXAUI for the 10G PHY.
 * @dev: Device structure for logging.
 *
 * Configures PMA POR and sets the PHY to Dune mode.
 * Waits for the mode to be established.
 */
void rxaui_init_10g(void)
{
    u32 val;

    printf("Initializing RXAUI for 10G\n");

    /* EEE Support (LPIDLE) Enable, RX FIFO auto clear enable, active HIGH */
    val = rxaui_read_phy_word(RXAUI_EEE_CTRL_VALUE);
    val |= 0xf8;            // f0 = enable lane
    rxaui_write_phy_word(RXAUI_REG_EEE_CTRL, val);

    /* Set Dune Mode */
    printf("Setting DUNE mode\n");
    rxaui_write_phy_word(RXAUI_REG_MODE_CTRL, RXAUI_MODE_DUNE_VALUE);

    rxaui_write_phy_word(0x0e7c, 0xc);

    printf("RXAUI 10G Configured (DUNE Mode Set)\n");
}

/**
 * mac_init_10g - Configure 10G MAC registers.
 * @dev: Device structure.
 * @mac_idx: MAC index (Always 0 for 10G).
 *
 * Return: SHIM_STATUS_SUCCESS on success.
 */
static int mac_init_10g(int mac_idx)
{
    u32 cmd_cfg;
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    u32 mac_val[2];

    printf("Configuring 10G MAC at base 0x%x\n", mac_base);

    /* Setting MAC address */
    memcpy(mac_val, hcp->mac_cfg[mac_idx].enetaddr, ARP_HLEN);
    shim_write_word(mac_base + R_MAC_0, mac_val[0]);
    shim_write_word(mac_base + R_MAC_1, mac_val[1]);

    /* Configure FIFO Sections for Cut-through */
    shim_write_word(mac_base + R_RX_FIFO_SECTIONS, XG_MAC_R_RX_FIFO_VAL);
    shim_write_word(mac_base + R_TX_FIFO_SECTIONS, XG_MAC_R_TX_FIFO_VAL);

    /* Configure MAC Command Config Enable TX, RX, Padding */
    shim_write_word(mac_base + R_COMMAND_CONFIG,
            MAC_CC_NULL |
            MAC_CC_TX_ENA | /* Enable outbound flow of pkts. */
            MAC_CC_RX_ENA | /* Enable inbound flow of pkts. */
            MAC_CC_SW_RESET |
            MAC_CC_TX_PAD_EN); /* Enable padding to the frame */

    /* Set Max Frame Length */
    shim_write_word(mac_base + R_FRM_LENGTH, XG_MAC_R_FRM_LENGTH_VAL);

    /* Set Interface Mode (XGMII) */
    shim_write_word(mac_base + R_IF_MODE, XG_MAC_R_IF_MODE_VAL);

    /* Apply hardware fixups */
    xgmii_fast_sim(mac_idx);
    rxaui_init_10g();

    /* Verify Configuration */
    cmd_cfg = shim_read_word(mac_base + R_COMMAND_CONFIG);
    printf("10G MAC Configured (Cmd: 0x%08x)\n", cmd_cfg);

    return 0;
}

/**
 * sgmii_fast_sim - Hardware specific fixups for 1G MACs.
 * @dev: Device structure.
 * @mac_idx: MAC index (1-4).
 *
 * Applies undocumented register writes required for SGMII signal integrity
 * and stabilization on specific hardware revisions.
 */
static void sgmii_fast_sim(int mac_idx)
{
    u32 sgmii_base;

    if (mac_idx < 1 || mac_idx >= MAX_MAC_CNT)
        return;

    sgmii_base = SGMII_BASE + ((mac_idx - 1) * SGMII_CONFIG_RANGE);

#ifdef CONFIG_AXIADO_AX3000
    /* SGMII PHY tuning sequence required for link stability. */
    shim_write_phy_word(sgmii_base + 0x0dd4, 0x00);
    shim_write_phy_word(sgmii_base + 0x070c, 0x00800000);
    shim_write_phy_word(sgmii_base + 0x0710, 0x00a00090);
    shim_write_phy_word(sgmii_base + 0x470c, 0x00800000);
    shim_write_phy_word(sgmii_base + 0x4710, 0x00a00090);
    shim_write_phy_word(sgmii_base + 0x0b24, 0x00000061);
    shim_write_phy_word(sgmii_base + 0x0b28, 0xffffff00);
    shim_write_phy_word(sgmii_base + 0x4b24, 0x00000061);
    shim_write_phy_word(sgmii_base + 0x4b28, 0xffffff00);
    shim_write_phy_word(sgmii_base + 0x0b88, 0x00000100);
    shim_write_phy_word(sgmii_base + 0x4b88, 0x00000100);
    shim_write_phy_word(sgmii_base + 0x0b8c, 0x00000000);
    shim_write_phy_word(sgmii_base + 0x4b8c, 0x00000000);
    shim_write_phy_word(sgmii_base + 0x0b6c, 0x00000000);
    shim_write_phy_word(sgmii_base + 0x0b70, 0x00000001);
    shim_write_phy_word(sgmii_base + 0x0b74, 0x40000102);
    shim_write_phy_word(sgmii_base + 0x0664, 0xb8000380);
    shim_write_phy_word(sgmii_base + 0x4b6c, 0x00000000);
    shim_write_phy_word(sgmii_base + 0x4b70, 0x00000001);
    shim_write_phy_word(sgmii_base + 0x4b74, 0x40000102);
    shim_write_phy_word(sgmii_base + 0x4664, 0xb8000380);
    shim_write_phy_word(sgmii_base + 0x1540, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1544, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1548, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x154c, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1550, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1554, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1558, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x155c, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1560, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1564, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1568, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x156c, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1570, 0xfffefffe);
    shim_write_phy_word(sgmii_base + 0x1574, 0x0000fffe);

    udelay(1); /* Wait for reset propagation */

    shim_write_phy_word(sgmii_base + 0x1954, 0x00);
    shim_write_phy_word(sgmii_base + 0x1958, 0x00);
    shim_write_phy_word(sgmii_base + 0x195c, 0x7d);
    shim_write_phy_word(sgmii_base + 0x1800, 0x000d);
#elif CONFIG_AXIADO_AX3005

    /* program_phy0_no_bandgap_rcomp_calib_sim */
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x22 << 2)), 0x04083789); //offset:1488
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x0a << 2)), 0x640f80a0); //offset:1428
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x0b << 2)), 0x20001f01); //offset:142c

    /* program_rc_phy_fast_detect */
    shim_write_phy_word(sgmii_base + ((0x01 << 10) + (0xc3 << 2)), 0x00800000); //offset:070c
    shim_write_phy_word(sgmii_base + ((0x01 << 10) + (0xc4 << 2)), 0x00a00090); //offset:0710

    /* program_phy0_pll_fast_lock */
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x6f << 2)), 0x00010001); //offset:15bc

    /* program_phy_0_no_offset_calib */
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xc9 << 2)), 0x00000061); //offset:0b24
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xca << 2)), 0xffffff00); //offset:0b28
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xa2 << 2)), 0x00020020); //offset:0a88
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xa4 << 2)), 0x43009000); //offset:0a90
    shim_write_phy_word(sgmii_base + ((0x01 << 10) + (0x0a << 2)), 0x0a0083e8); //offset:0428

    /* program_phy_0_fast_RxEq */
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x6f << 2)), 0x00010001); //offset:15bc

    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xe3 << 2)), 0x00000000); //offset:0b8c
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xdb << 2)), 0x00000001); //offset:0b6c
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xdc << 2)), 0x00010001); //offset:0b70
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xdd << 2)), 0x40000102); //offset:0b74
    shim_write_phy_word(sgmii_base + ((0x01 << 10) + (0x99 << 2)), 0xb8000380); //offset:0664
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x50 << 2)), 0xfffefffe); //offset:1540
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x51 << 2)), 0xfffefffe); //offset:1544
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x52 << 2)), 0xfffefffe); //offset:1548
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x53 << 2)), 0xfffefffe); //offset:154c
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x54 << 2)), 0xfffefffe); //offset:1550
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x55 << 2)), 0xfffefffe); //offset:1554
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x56 << 2)), 0xfffefffe); //offset:1558
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x57 << 2)), 0xfffefffe); //offset:155c
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x58 << 2)), 0xfffefffe); //offset:1560
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x59 << 2)), 0xfffefffe); //offset:1564
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x5a << 2)), 0xfffefffe); //offset:1568
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x5b << 2)), 0xfffefffe); //offset:156c
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x5c << 2)), 0xfffefffe); //offset:1570
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x5d << 2)), 0x0000fffe); //offset:1574
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xcb << 2)), 0xffffffff); //offset:0b2c
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xce << 2)), 0xffffffff); //offset:0b38
    shim_write_phy_word(sgmii_base + ((0x02 << 10) + (0xcf << 2)), 0xffffffff); //offset:0b3c

    shim_write_phy_word(sgmii_base + ((0x04 << 10) + (0x24 << 2)), 0x23810c81); //configure pll0 postdiv offset:1090
    shim_write_phy_word(sgmii_base + ((0x03 << 10) + (0x75 << 2)), 0x00000000);          //offset:0dd4
    shim_write_phy_word(sgmii_base + ((0x05 << 10) + (0x24 << 2)), 0x00f08098);          //offset:1490

    shim_write_phy_word(sgmii_base + ((0x6 << 10) + (0x55 << 2)), 0x00000000);           //offset:1954
    shim_write_phy_word(sgmii_base + ((0x6 << 10) + (0x56 << 2)), 0x00000000);           //offset:1958
    shim_write_phy_word(sgmii_base + ((0x6 << 10) + (0x57 << 2)), 0x0000007e);           //offset:195c

    // enable GTX_CLK and RX_CLK clock stop capability, on GMII interface
    shim_write_phy_word(sgmii_base + ((0x6 << 10) + (0x00 << 2)), 0x0000000d);           //offset:1800                                                                               
    shim_write_phy_word(sgmii_base + 0x0ddc , 0x0000001b);
    shim_write_phy_word(sgmii_base + 0x0800 , 0x85000002);
    shim_write_phy_word(sgmii_base + 0x0400 , 0x00086018);
    shim_write_phy_word(sgmii_base + 0x0404 , 0x0010a018);
    shim_write_phy_word(sgmii_base + 0x0408 , 0x04000018);
    shim_write_phy_word(sgmii_base + 0x0bd0 , 0x0ff03355);
    shim_write_phy_word(sgmii_base + 0x0de0 , 0x00000098);
    shim_write_phy_word(sgmii_base + 0x0de4 , 0x00000000);
    shim_write_phy_word(sgmii_base + 0x0de8 , 0x00000000);

    shim_write_phy_word(sgmii_base + 0x2c, 0x00C10C92);  
    shim_write_phy_word(sgmii_base + 0x42c, 0x00000011);
#endif
}

/*
 * Enable GMII/NCSI on the port. rmii_mode 0: output; 1: input.
 * Only the NCSI bits change, so HOST_TX_FIFO_EN set by eth_set_eipbypass()
 * survives: call this after eth_set_eipbypass().
 */
static void shim_mac_set_ncsi(u8 mac_idx, bool enable, bool master){
    u32 mac_base = mac_idx * GMII_PORT_CONTROL_OFFSET;
	u32 val;

    val = shim_read_word(mac_base);
    val &= ~GMII_PORT_NCSI_MASK;
    if (enable) {
        val |= (NCSI_EN_BIT | REFCLK100M_SEL);
        if (master)
            val &= ~NCSI_CLKSEL_BIT;
        else
            val |= NCSI_CLKSEL_BIT;
    }

    shim_write_word(mac_base, val);
}

/* Reset the 1G MAC so a restart (e.g. 100M -> 1G) begins from a clean state */
static int mac_reset_1g(int mac_idx)
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    u32 regval;
    int ret;

    shim_write_word(mac_base + R_COMMAND_CONFIG, MAC_CC_NULL);
    shim_write_word(mac_base + R_COMMAND_CONFIG, MAC_CC_SW_RESET);

    ret = read_poll_timeout(shim_read_word, regval,
            !(regval & MAC_CC_SW_RESET), 1000,
            MAC_SW_RESET_TIMEOUT_US,
            mac_base + R_COMMAND_CONFIG);
    if (ret)
        printf("MAC-%d SW_RESET timeout (COMMAND_CONFIG 0x%08x)\n",
                mac_idx, regval);

    return ret;
}

/**
 * mac_init_1g - Configure 1G MAC registers.
 * @dev: Device structure.
 * @mac_idx: MAC index (1-4).
 *
 * Return: SHIM_STATUS_SUCCESS on success.
 */
static int mac_init_1g(int mac_idx)
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    u32 cmd_cfg;
    u32 mac_val[2];
    int ret;

    printf("Configuring 1G MAC-%d at base 0x%x\n", mac_idx, mac_base);

    ret = mac_reset_1g(mac_idx);
    if (ret)
        return ret;

    /* Setting Mac address */
    memcpy(mac_val, hcp->mac_cfg[mac_idx].enetaddr, ARP_HLEN);
    shim_write_word(mac_base + R_MAC_0, mac_val[0]);
    shim_write_word(mac_base + R_MAC_1, mac_val[1]);

    /* Configure FIFO Sections */
    shim_write_word(mac_base + R_RX_FIFO_SECTIONS, MAC_1G_R_RX_FIFO_VAL);
    shim_write_word(mac_base + R_TX_FIFO_SECTIONS, MAC_1G_R_TX_FIFO_VAL);

    /* Configure MAC Command Config,Enable TX, RX, Padding */
    shim_write_word(mac_base + R_COMMAND_CONFIG,
            MAC_CC_NULL |
            MAC_CC_TX_ENA | /* Enable outbound flow of pkts. */
            MAC_CC_RX_ENA | /* Enable inbound flow of pkts. */
            MAC_CC_CRC_FWD |
            MAC_CC_SW_RESET |
            MAC_CC_TX_PAD_EN); /* Enable padding to the frame */

    /* Set Max Frame Length */
    shim_write_word(mac_base + R_FRM_LENGTH, MAC_1G_R_FRM_LENGTH_VAL);

    /* Disable RMII mode */
    shim_mac_set_ncsi(mac_idx, false, false);

    /* Set Interface Mode (GMII) */
    shim_write_word(mac_base + R_IF_MODE, MAC_1G_R_IF_MODE_VAL);

    /* Apply hardware fixups */
    sgmii_fast_sim(mac_idx);

    /* Verify Configuration */
    cmd_cfg = shim_read_word(mac_base + R_COMMAND_CONFIG);
    printf("1G MAC-%d Configured (Cmd: 0x%08x)\n", mac_idx, cmd_cfg);

    return 0;
}

/**
 * mac_init_100m - Configure RMII MAC registers.
 * @dev: Device structure.
 * @mac_idx: MAC index (1-4).
 *
 * Return: SHIM_STATUS_SUCCESS on success.
 */
static int mac_init_100m(int mac_idx)
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    u32 cmd_cfg;
    u32 mac_val[2];
    int ret;

    printf("Configuring 1G MAC-%d at base 0x%x\n", mac_idx, mac_base);

    ret = mac_reset_1g(mac_idx);
    if (ret)
        return ret;

    /* Setting Mac address */
    memcpy(mac_val, hcp->mac_cfg[mac_idx].enetaddr, ARP_HLEN);
    shim_write_word(mac_base + R_MAC_0, mac_val[0]);
    shim_write_word(mac_base + R_MAC_1, mac_val[1]);

    /* Configure FIFO Sections */
    shim_write_word(mac_base + R_RX_FIFO_SECTIONS, MAC_1G_R_RX_FIFO_VAL);
    shim_write_word(mac_base + R_TX_FIFO_SECTIONS, MAC_1G_R_TX_FIFO_VAL);

    /* Configure MAC Command Config,Enable TX, RX, Padding */
    shim_write_word(mac_base + R_COMMAND_CONFIG,
            MAC_CC_NULL |
            MAC_CC_TX_ENA | /* Enable outbound flow of pkts. */
            MAC_CC_RX_ENA | /* Enable inbound flow of pkts. */
            MAC_CC_CRC_FWD |
            MAC_CC_SW_RESET |
            MAC_CC_TX_PAD_EN); /* Enable padding to the frame */

    /* Set Max Frame Length */
    shim_write_word(mac_base + R_FRM_LENGTH, MAC_1G_R_FRM_LENGTH_VAL);

    /* Set Interface Mode (GMII) */
    shim_write_word(mac_base + R_IF_MODE, MAC_MII_R_IF_MODE_VAL);

    shim_mac_set_ncsi(mac_idx, true, true);

    /* Verify Configuration */
    cmd_cfg = shim_read_word(mac_base + R_COMMAND_CONFIG);
    printf("1G MAC-%d Configured (Cmd: 0x%08x)\n", mac_idx, cmd_cfg);

    return 0;
}

static int mac_basic_init(u8 mac_idx, ax_phy_interface_t phy_interface)
{
    int ret;

    if (mac_is_enabled(mac_idx)) {
        switch (phy_interface) {
            case AX_PHY_INTERFACE_MODE_RMII:
            case AX_PHY_INTERFACE_MODE_NCSI:	/* same MAC setup, no PHY behind it */
                ret = mac_init_100m(mac_idx);
                break;
            case AX_PHY_INTERFACE_MODE_SGMII:
                ret = mac_init_1g(mac_idx);
                break;
            case AX_PHY_INTERFACE_MODE_XGMII:
                ret = mac_init_10g(mac_idx);
                break;
            case AX_PHY_INTERFACE_MODE_INTERNAL:
                ret = 0;
                break;
            default:
                printf("Speed unsupported\n");
                return -EINVAL;
        }

        if (ret) {
            printf("mac_init for mac_idx(%d) failed. ret_status: %d\n",
                    mac_idx, ret);
            return ret;
        }
    }

    return 0;
}

/**
 * port_set_hfifo_mode - Set a MAC-port for Host FIFO Mode.
 *
 * The particular MAC port will be used by Host FIFO for send/recv data
 */
int port_set_hfifo_mode(u8 mac_idx)
{
    u32 val, reg;
    u8 port;
    u8 i;

    if (!mac_idx) {
        port = 4;
    } else if (mac_idx < MAX_MAC_CNT) {
        port = mac_idx - 1;
    }

    /* Port selection and reset */
    /* refer, for one example: $HOME-DVT/.../02172023/dv/KIRKWOOD/tests/gmii_host_pkt/mac_run_sim_test.c
     * #define RX_FIFO_SEL			 4
     *  RX_FIFO_0: 6(portselect)	5(portselect) 	4(portselect)	3	2	1	0(rst)
     *  654	0	=>port0 -mac0   (GMII-0)
     *  654	1	=>port1 -mac1	(GMII-1..)
     *  654	2	=>port2	-mac2	(SGMII-2: SB-1)
     *  654	3	=>port3	-mac3	(GMII-3: SB-2)
     *  654	4	=>port4	-mac4	(XGMII) //This is MAC4 here is XGE!!!!!
     */
    /* Enable-capture on given port so that pkt goes to HostPktBuffer instead of EIP-inline (Applies to both tx/rx)*/
    /* NOTE: Following sequence MUST be adhered to lock on host processing */

    /* Reset host rx-fifo */
    reg = RX_PACKET_FIFO_0;
    val = shim_read_word(reg);
    val |= BIT(RX_FIFO_RST);
    shim_write_word(reg, val);

    /* Port Selection */
    val = shim_read_word(reg);
    val |= port << RX_FIFO_SEL;
    shim_write_word(reg, val);

    for(i = 0; i < MAX_MAC_CNT; i++) {
        reg = REG_XGE_PORT_CTRL + (i * sizeof(u32));
        val = shim_read_word(reg);
        val &= ~BIT(HOST_TX_FIFO_EN);
        shim_write_word(reg, val);
    }

    /* lock MAC port for host-tx-buffer */
    reg = REG_XGE_PORT_CTRL + (mac_idx * sizeof(u32));
    val = shim_read_word(reg);
    val |= BIT(HOST_TX_FIFO_EN);
    shim_write_word(reg, val);

    /* Reset tx fifos */
    reg = TX_PACKET_FIFO_0;
    val = shim_read_word(reg);
    val |= BIT(TX_FIFO_RST);
    shim_write_word(reg, val);

    printf("MAC-%d is set to Host FIFO mode\n", mac_idx);
    return 0;
}



/*
 * Enable the near-end loopback (internal loop) on XGMII SerDes lanes 0 and 1
 * (offsets 0x0xxx and 0x4xxx):
 *   0x0010: write 0x020000a2
 *   0x001c: write 0x020000c4
 *   0x0044: write 0x00026490
 * This step can be skipped by connecting TXP/N to RXP/N on the pads
 * (external loop).
 */
static const u32 xgmii_near_lb_regs[] = {
    0x0010, 0x4010, 0x001c, 0x401c, 0x0044, 0x4044,
};
static u32 xgmii_near_lb_saved[ARRAY_SIZE(xgmii_near_lb_regs)];
static bool xgmii_near_lb_enabled;

#define XGMII_LANE1_OFFSET 0x4000

/* Same value goes to lane 0 and lane 1; 50 ms settle after each step */
static const struct { u32 off; u32 val; } xgmii_near_lb_seq[] = {
    { 0x0010, 0x020000a2 }, { 0x001c, 0x020000c4 }, { 0x0044, 0x00026490 },
};

static void xgmii_set_near_loopback(bool enable)
{
    int i;

    if (enable == xgmii_near_lb_enabled)
        return;

    if (enable) {
        for (i = 0; i < ARRAY_SIZE(xgmii_near_lb_regs); i++)
            xgmii_near_lb_saved[i] =
                shim_read_phy_word(RXAUI_BASE + xgmii_near_lb_regs[i]);

        for (i = 0; i < ARRAY_SIZE(xgmii_near_lb_seq); i++) {
            shim_write_phy_word(RXAUI_BASE + xgmii_near_lb_seq[i].off,
                    xgmii_near_lb_seq[i].val);
            shim_write_phy_word(RXAUI_BASE + XGMII_LANE1_OFFSET +
                    xgmii_near_lb_seq[i].off,
                    xgmii_near_lb_seq[i].val);
            mdelay(50);
        }
    } else {
        /* Restore the values saved on enable, in reverse order */
        for (i = ARRAY_SIZE(xgmii_near_lb_regs) - 1; i >= 0; i--)
            shim_write_phy_word(RXAUI_BASE + xgmii_near_lb_regs[i],
                    xgmii_near_lb_saved[i]);
    }

    xgmii_near_lb_enabled = enable;
}

static int shim_mac_set_internal_loopback(u8 mac_idx, bool enable) 
{
    u32 base;
    u32 reg_val;
    if (mac_idx) {
        base = SGMII_BASE + (mac_idx - 1) * SGMII_CONFIG_RANGE;

        reg_val = shim_read_phy_word(base + 0x001c);
        if (enable) {
            reg_val |= BIT(7); //TX_NEAR_LPBK_EN
        } else {
            reg_val &= ~BIT(7); //TX_NEAR_LPBK_EN
        }
        shim_write_phy_word(base + 0x001c, reg_val);

        reg_val = shim_read_phy_word(base + 0x0010);
        if (enable) {
            reg_val |= BIT(1); //RX_NEAR_LPBK_EN
        } else {
            reg_val &= ~BIT(1); //RX_NEAR_LPBK_EN
        }
        shim_write_phy_word(base + 0x0010, reg_val);
    } else { /* Config for XGMII port */
        xgmii_set_near_loopback(enable);
    }

    return 0;
}

int shim_mac_init(u8 mac_idx, ax_phy_interface_t phy_interface)
{
    int ret;

    printf("Initializing shim and mac configuration\n");

    /* 1. Initialization of all MACs */
    ret = mac_basic_init(mac_idx, phy_interface);
    if (ret) {
        printf("MAC initialization failed. ret: %d\n", ret);
        return ret;
    }
    printf("MAC basic init done\n");

    /* 2. Reset MAC port */
    mac_reset_port(mac_idx);
    printf("Reset MAC port done\n");

#ifdef CONFIG_AXIADO_HCP_DATAPATH_HFIFO
    ret = port_set_hfifo_mode(mac_idx);
    if (ret) {
        return ret;
    }
    printf("Enable Host FIFO mode\n");
#elif CONFIG_AXIADO_HCP_DATAPATH_EIP
	/* 3. Inline CD and TR config */
	ret = shim_inline_cd_config(mac_idx);
	if (ret) {
		printf("Inline CD config failed. ret: %d\n", ret);
		return ret;
	}
	printf("Inline CD config done\n");

	/* 4. TDEST masking */
	printf("Configuring Tdest masking\n");
	ret = tdest_mask_config(mac_idx);
	if (ret) {
		/* Note: TDEST mask failure is logged but treated as non-fatal
		 * to allow partial driver functionality.
		 */
		printf("Tdest mask config failed. ret: %d\n", ret);
	}
#endif

    if (phy_interface == AX_PHY_INTERFACE_MODE_INTERNAL) {
        shim_mac_set_internal_loopback(mac_idx, true);
        printf("Enable Internal PHY Loopback\n");
    } else {
        shim_mac_set_internal_loopback(mac_idx, false);
    }

    if ((!mac_idx) | (phy_interface != AX_PHY_INTERFACE_MODE_SGMII))
        return 0;

    ret = shim_wait_phy_linkup(mac_idx);
    if (ret) {
        pr_err("Internal PHY - Link Down!\n");
        return ret;
    }
    printf("Internal PHY - Link Up!\n");

    return 0;
}

int shim_mac_set_promisc(u8 mac_idx, bool enable)
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    u32 val;

    /* Configure MAC Command Config,Enable TX, RX, Padding */
    val = shim_read_word(mac_base + R_COMMAND_CONFIG);
    if (enable)
        val |= MAC_CC_PROMIS_EN;
    else
        val &= ~MAC_CC_PROMIS_EN; 
    shim_write_word(mac_base + R_COMMAND_CONFIG, val);

    return 0;
}

int shim_mac_get_hwaddr(u8 mac_idx, unsigned char *addr) 
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    u32 mac_val[2];

    mac_val[0] = shim_read_word(mac_base + R_MAC_0);
    mac_val[1] = shim_read_word(mac_base + R_MAC_1);
    memcpy(hcp->mac_cfg[mac_idx].enetaddr, mac_val, ARP_HLEN);

    return 0;
}

int shim_mac_set_hwaddr(u8 mac_idx, unsigned char *addr)
{
    u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
    u32 mac_val[2];

    memcpy(mac_val, hcp->mac_cfg[mac_idx].enetaddr, ARP_HLEN);
    shim_write_word(mac_base + R_MAC_0, mac_val[0]);
    shim_write_word(mac_base + R_MAC_1, mac_val[1]);

    return 0;
}

/**
 * is_rx_local_fault - Check if MAC has RX local fault.
 * @mac_idx: MAC index (0-4).
 *
 * Return: true if RX local fault is set, false otherwise.
 */
bool is_rx_local_fault(u8 mac_idx)
{
	u32 mac_base;
	u32 mac_status;

	if (mac_idx >= MAX_MAC_CNT)
		return false;

	mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
	mac_status = shim_read_word(mac_base + R_STATUS);
	if (mac_status & BIT(0)) {
		/* R_STATUS BIT(0) is a latching fault indicator. The first read
		 * clears the latch. Read again to get the live fault state,
		 * so transient faults during RXAUI link negotiation do not
		 * incorrectly trigger the phy-reset retry loop.
		 */
		mac_status = shim_read_word(mac_base + R_STATUS);
	}

	return !!(mac_status & BIT(0));
}

/**
 * shim_fifo_reset - Reset the SHIM FIFO for a specific MAC.
 * @mac_idx: MAC index.
 *
 * Return: true on success, false on timeout.
 */
bool shim_fifo_reset(u8 mac_idx)
{
	u32 val;
	int ret;
	u32 reg_offset = REG_XGE_SHIM_FIFO + (mac_idx * 4);

	if (mac_idx >= MAX_MAC_CNT)
		return false;

	/* Poll condition:
	 * Wait until (TX_EMPTY && RX_EMPTY) AND (No TX Overflow && No RX Overflow).
	 * If condition fails, perform reset.
	 */
	ret = read_poll_timeout(shim_read_word, reg_offset, val,
				 ((val & BIT(BIT_TX_EMPTY)) &&
				  (val & BIT(BIT_RX_EMPTY)) &&
				  !(val & BIT(SHIM_MAC_TX_OVFLOW_BIT)) &&
				  !(val & BIT(SHIM_MAC_RX_OVFLOW_BIT))),
				 SHIM_RESET_RETRY_DELAY,
				 SHIM_RESET_RETRY_DELAY * SHIM_RESET_RETRY_MAX);

	if (ret) {
		/* Timeout occurred, try forcing a reset */
		val = shim_read_word(reg_offset);
		val |= (BIT(BIT_TX_RST) | BIT(BIT_RX_RST));
		shim_write_word(reg_offset, val);
		udelay(SHIM_RESET_RETRY_DELAY);

		/* Re-read to check if reset cleared the bits (optional check) */
		val = shim_read_word(reg_offset);
		if (!((val & BIT(BIT_TX_EMPTY)) && (val & BIT(BIT_RX_EMPTY)))) {
			printf("MAC-%d: FIFO reset failed (Val: 0x%x)\n",
				 mac_idx, val);
			return false;
		}
	}

	return true;
}

/**
 * shim_mac_soft_reset - Soft reset the particular MAC.
 */
void shim_mac_soft_reset(u8 mac_idx)
{
	u32 port_ctrl = REG_XGE_PORT_CTRL + (mac_idx * 4);
	u32 mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
	u32 val;

	printf("Port Soft Reset MAC-%u\n", mac_idx);

	val = shim_read_word(port_ctrl);

	/* RXAUI/SGMII RESET - reset */
	val &= ~(BIT(BIT_PHY_SOFT_RESET));
	shim_write_word(port_ctrl, val);
	udelay(SHIM_RESET_RETRY_DELAY);

	/* RXAUI/SGMII RESET - set */
	val |= (BIT(BIT_PHY_SOFT_RESET));
	shim_write_word(port_ctrl, val);
	udelay(SHIM_RESET_RETRY_DELAY);

	/* RXAUI/SGMII RESET - reset */
	val &= ~(BIT(BIT_PHY_SOFT_RESET));
	shim_write_word(port_ctrl, val);
	/* delay for reset to propagate */
	udelay(PHY_INIT_DELAY_US);

	/* disable TX/RX */
	val = shim_read_word(mac_base + R_COMMAND_CONFIG);
	val &= ~(MAC_CC_TX_ENA);
	val &= ~(MAC_CC_RX_ENA);
	shim_write_word(mac_base + R_COMMAND_CONFIG, val);

	/* MAC SW Reset */
	val |= MAC_CC_SW_RESET;
	shim_write_word(mac_base + R_COMMAND_CONFIG, val);
	udelay(PHY_INIT_DELAY_US);

	/* Reset Tx/Rx */
	shim_fifo_reset(mac_idx);

	/* Enable Tx/Rx */
	val &= ~(MAC_CC_SW_RESET);
	val |= MAC_CC_TX_ENA | MAC_CC_RX_ENA;
	shim_write_word(mac_base + R_COMMAND_CONFIG, val);
}

/**
 * shim_fifo_reset_all - Reset FIFOs for all enabled MACs.
 */
void shim_fifo_reset_all(void)
{
	int i;

	for (i = 0; i < MAX_MAC_CNT; i++) {
        shim_fifo_reset(i);
	}
}

/**
 * shim_mac_disable - Disable TX/RX for a specific MAC.
 * @mac_idx: MAC index (0-4).
 */
void shim_mac_disable(int mac_idx)
{
	u32 mac_base;

	if (mac_idx < 0 || mac_idx >= MAX_MAC_CNT)
		return;

	mac_base = MAC_BASE_OFFSET + (mac_idx * MAC_CONFIG_BYTE_CNT);
	shim_write_word(mac_base + R_COMMAND_CONFIG, MAC_CC_NULL);
}

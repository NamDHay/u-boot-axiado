// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2026
 * Nguyen Nam Huy hnnguyen@axiado.com
 *
 * ax_mdio: raw MDIO bus access (ax_mdio.h).
 * ax_mii:  PHY level access (ax_phy.h): ID, driver, reset, config, link.
 * A bus exists only after its controller is probed (e.g. 'ax_net probe').
 */

#include <command.h>
#include <stdio.h>
#include <linux/string.h>
#include "ax_mdio.h"
#include "ax_phy.h"

#define MDIO_SCAN_ADDRS	32

static ulong arg(char *const argv[], int i)
{
	return simple_strtoul(argv[i], NULL, 0);
}

static int mdio_err(const char *what, int ret)
{
	printf("%s failed (%d)%s\n", what, ret,
	       ret == -ENODEV ? ": bus not probed, or PHY address not on the bus" : "");
	return CMD_RET_FAILURE;
}

/* ax_mdio scan <bus> : C22 ID of every address */
static int do_ax_mdio_scan(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	int bus = argc > 1 ? arg(argv, 1) : 0, addr, found = 0;
	u16 id1, id2;

	for (addr = 0; addr < MDIO_SCAN_ADDRS; addr++) {
		if (ax_mdio_read_id(bus, addr, AX_MDIO_DEVAD_NONE, &id1, &id2))
			continue;
		if ((id1 == 0xffff && id2 == 0xffff) || (!id1 && !id2))
			continue;
		found++;
		printf("addr %2d: id=0x%04x%04x\n", addr, id1, id2);
	}
	printf("%d device on MDIO bus %d\n", found, bus);

	return found ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* ax_mdio read <bus> <addr> <reg> [devad] */
static int do_ax_mdio_read(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	int devad = argc > 4 ? arg(argv, 4) : AX_MDIO_DEVAD_NONE;
	int ret;

	if (argc < 4)
		return CMD_RET_USAGE;

	ret = ax_mdio_read(arg(argv, 1), arg(argv, 2), devad, arg(argv, 3));
	if (ret < 0)
		return mdio_err("read", ret);

	printf("0x%04x\n", ret & 0xffff);
	return CMD_RET_SUCCESS;
}

/* ax_mdio write <bus> <addr> <reg> <val> [devad] */
static int do_ax_mdio_write(struct cmd_tbl *cmdtp, int flag,
			    int argc, char *const argv[])
{
	int devad = argc > 5 ? arg(argv, 5) : AX_MDIO_DEVAD_NONE;
	int ret;

	if (argc < 5)
		return CMD_RET_USAGE;

	ret = ax_mdio_write(arg(argv, 1), arg(argv, 2), devad, arg(argv, 3),
			    arg(argv, 4));
	return ret ? mdio_err("write", ret) : CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_mdio,
	"scan [bus] - list the devices answering on the bus (default 0)\n"
	"ax_mdio read <bus> <addr> <reg> [devad] - read a register (devad: Clause 45)\n"
	"ax_mdio write <bus> <addr> <reg> <val> [devad] - write a register\n");

U_BOOT_CMD_WITH_SUBCMDS(ax_mdio, "Axiado MDIO bus test", ax_mdio_help_text,
	U_BOOT_SUBCMD_MKENT(scan, 2, 1, do_ax_mdio_scan),
	U_BOOT_SUBCMD_MKENT(read, 5, 1, do_ax_mdio_read),
	U_BOOT_SUBCMD_MKENT(write, 6, 1, do_ax_mdio_write));

/* ---- ax_mii ---- */

static const struct { const char *name; ax_phy_interface_t mode; } mii_ifaces[] = {
	{ "sgmii", AX_PHY_INTERFACE_MODE_SGMII },
	{ "rgmii", AX_PHY_INTERFACE_MODE_RGMII },
	{ "rmii", AX_PHY_INTERFACE_MODE_RMII },
	{ "2500basex", AX_PHY_INTERFACE_MODE_2500BASEX },
	{ "5gbaser", AX_PHY_INTERFACE_MODE_5GBASER },
	{ "10gbaser", AX_PHY_INTERFACE_MODE_10GBASER },
	{ "usxgmii", AX_PHY_INTERFACE_MODE_USXGMII },
	{ "xaui", AX_PHY_INTERFACE_MODE_XAUI },
	{ "rxaui", AX_PHY_INTERFACE_MODE_RXAUI },
};

/* argv: <cmd> <bus> <addr> [iface]; iface defaults to sgmii */
static int mii_connect(struct ax_phy_dev *phy, int argc, char *const argv[])
{
	ax_phy_interface_t mode = AX_PHY_INTERFACE_MODE_SGMII;
	int i, ret;

	if (argc > 3) {
		for (i = 0; i < ARRAY_SIZE(mii_ifaces); i++)
			if (!strcmp(argv[3], mii_ifaces[i].name))
				break;
		if (i == ARRAY_SIZE(mii_ifaces)) {
			printf("unknown interface '%s'\n", argv[3]);
			return -EINVAL;
		}
		mode = mii_ifaces[i].mode;
	}

	ret = ax_phy_connect(phy, arg(argv, 1), arg(argv, 2), mode);
	return ret ? mdio_err("PHY connect", ret) : 0;
}

static int do_ax_mii_info(struct cmd_tbl *cmdtp, int flag,
			  int argc, char *const argv[])
{
	struct ax_phy_dev phy;

	if (argc < 3)
		return CMD_RET_USAGE;
	if (mii_connect(&phy, argc, argv))
		return CMD_RET_FAILURE;

	printf("PHY %d:%d  id=0x%08x  driver=%s\n", phy.bus, phy.addr,
	       phy.phy_id, phy.drv->name);
	printf("supported=0x%08x  BMCR=0x%04x  BMSR=0x%04x\n", phy.supported,
	       ax_phy_read(&phy, MII_BMCR) & 0xffff,
	       ax_phy_read(&phy, MII_BMSR) & 0xffff);

	return CMD_RET_SUCCESS;
}

static int do_ax_mii_reset(struct cmd_tbl *cmdtp, int flag,
			   int argc, char *const argv[])
{
	struct ax_phy_dev phy;
	int ret;

	if (argc < 3)
		return CMD_RET_USAGE;
	if (mii_connect(&phy, argc, argv))
		return CMD_RET_FAILURE;

	ret = ax_phy_reset(&phy);
	if (ret)
		return mdio_err("reset", ret);
	printf("PHY %d:%d reset done\n", phy.bus, phy.addr);

	return CMD_RET_SUCCESS;
}

static int do_ax_mii_config(struct cmd_tbl *cmdtp, int flag,
			    int argc, char *const argv[])
{
	struct ax_phy_dev phy;
	int ret;

	if (argc < 3)
		return CMD_RET_USAGE;
	if (mii_connect(&phy, argc, argv))
		return CMD_RET_FAILURE;

	ret = ax_phy_config(&phy);
	if (ret < 0)
		return mdio_err("config", ret);
	printf("PHY %d:%d (%s) configured\n", phy.bus, phy.addr, phy.drv->name);

	return CMD_RET_SUCCESS;
}

/* config + wait for link, then print link / speed / duplex */
static int do_ax_mii_link(struct cmd_tbl *cmdtp, int flag,
			  int argc, char *const argv[])
{
	struct ax_phy_dev phy;
	int ret;

	if (argc < 3)
		return CMD_RET_USAGE;
	if (mii_connect(&phy, argc, argv))
		return CMD_RET_FAILURE;

	ret = ax_phy_config(&phy);
	if (ret < 0)
		return mdio_err("config", ret);
	ret = ax_phy_startup(&phy);
	if (ret)
		return mdio_err("startup", ret);

	printf("PHY %d:%d (%s): link %s, %d Mb/s, %s duplex\n", phy.bus,
	       phy.addr, phy.drv->name, phy.link ? "up" : "down", phy.speed,
	       phy.duplex == DUPLEX_FULL ? "full" : "half");

	return phy.link ? CMD_RET_SUCCESS : CMD_RET_FAILURE;
}

/* loopback <bus> <addr> <10|100|1000|off>: set it, then read BMCR/BMSR back */
static int do_ax_mii_loopback(struct cmd_tbl *cmdtp, int flag,
			      int argc, char *const argv[])
{
	struct ax_phy_dev phy;
	bool on;
	int ret;

	if (argc < 4)
		return CMD_RET_USAGE;
	on = strcmp(argv[3], "off");
	if (mii_connect(&phy, 3, argv))
		return CMD_RET_FAILURE;

	ret = ax_phy_loopback(&phy, on, on ? arg(argv, 3) : 0);
	if (ret)
		return mdio_err(on ? "loopback" : "loopback off", ret);

	printf("PHY %d:%d (%s): loopback %s", phy.bus, phy.addr, phy.drv->name,
	       on ? "on" : "off");
	if (on)
		printf(", link up, %d Mb/s full duplex", phy.speed);
	printf("  BMCR=0x%04x\n", ax_phy_read(&phy, MII_BMCR) & 0xffff);

	return CMD_RET_SUCCESS;
}

static int do_ax_mii_dump(struct cmd_tbl *cmdtp, int flag,
			  int argc, char *const argv[])
{
	struct ax_phy_dev phy;
	int reg, val;

	if (argc < 3)
		return CMD_RET_USAGE;
	if (mii_connect(&phy, argc, argv))
		return CMD_RET_FAILURE;

	for (reg = 0; reg < 32; reg++) {
		val = ax_phy_read(&phy, reg);
		if (val < 0)
			return mdio_err("read", val);
		printf("%02d: 0x%04x%s", reg, val & 0xffff,
		       (reg % 4 == 3) ? "\n" : "   ");
	}

	return CMD_RET_SUCCESS;
}

U_BOOT_LONGHELP(ax_mii,
	"info <bus> <addr> [iface] - PHY id, matched driver, BMCR/BMSR\n"
	"ax_mii reset <bus> <addr> [iface] - soft reset\n"
	"ax_mii config <bus> <addr> [iface] - run the driver config\n"
	"ax_mii link <bus> <addr> [iface] - config, wait for link, show speed/duplex\n"
	"ax_mii loopback <bus> <addr> <10|100|1000|off> - PHY loopback, forced speed, checks link\n"
	"ax_mii dump <bus> <addr> [iface] - registers 0..31 (clause 22)\n"
	"  iface: sgmii (default), rgmii, rmii, 2500basex, 5gbaser, 10gbaser, usxgmii, xaui, rxaui\n");

U_BOOT_CMD_WITH_SUBCMDS(ax_mii, "Axiado MII PHY test", ax_mii_help_text,
	U_BOOT_SUBCMD_MKENT(info, 4, 1, do_ax_mii_info),
	U_BOOT_SUBCMD_MKENT(reset, 4, 1, do_ax_mii_reset),
	U_BOOT_SUBCMD_MKENT(config, 4, 1, do_ax_mii_config),
	U_BOOT_SUBCMD_MKENT(link, 4, 1, do_ax_mii_link),
	U_BOOT_SUBCMD_MKENT(loopback, 4, 1, do_ax_mii_loopback),
	U_BOOT_SUBCMD_MKENT(dump, 4, 1, do_ax_mii_dump));

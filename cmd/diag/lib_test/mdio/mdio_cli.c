// SPDX-License-Identifier: GPL-2.0+
#include <cli.h>
#include <command.h>
#include <console.h>
#include <time.h>
#include <vsprintf.h>
#include <linux/bitops.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/mdio.h>
#include <linux/mii.h>
#include <linux/string.h>
#include "ax_mdio.h"
#include "eth_reg.h"
#include "eth_phy_table.h"

#define MDIO_CLI_BUS_MAX	GMII_PORT_COUNT
#define MDIO_CLI_ADDR_CNT	32
#define MDIO_CLI_PROMPT_LEN	32
#define MDIO_CLI_RESET_TIMEOUT_MS	500
#define DP83822_PHYSTS		0x10
#define RTL8211F_PHYSR_PAGE	0xa43
#define RTL8211F_PHYSR		0x1a
#define M88E1512_COPPER_STATUS	17

struct mdio_cli_phy {
	bool found;
	u16 id1;
	u16 id2;
};

struct mdio_cli_sel {
	bool valid;
	int bus;
	int addr;
	int devad;
	u16 id1;
	u16 id2;
	const struct ax_phy_desc *desc;
	u8 speed;
	u16 page;
};

struct mdio_cli_status {
	bool link;
	bool full;
	int speed;
	u16 raw;
};

static struct mdio_cli_sel mdio_sel;

static int mdio_cli_devad(int bus)
{
	return bus ? MDIO_DEVAD_NONE : MDIO_MMD_PMAPMD;
}

static bool mdio_cli_id_valid(u16 id)
{
	return id != 0x0000 && id != 0xffff;
}

static bool mdio_cli_read_phy(int bus, int addr, struct mdio_cli_phy *phy)
{
	phy->found = false;
	if (ax_mdio_read_id(bus, addr, mdio_cli_devad(bus), &phy->id1,
			    &phy->id2))
		return false;
	phy->found = mdio_cli_id_valid(phy->id1) && mdio_cli_id_valid(phy->id2);
	return phy->found;
}

static void mdio_cli_read_bus(int bus, struct mdio_cli_phy *tbl)
{
	int addr;

	ax_mdio_reset(bus);
	for (addr = 0; addr < MDIO_CLI_ADDR_CNT; addr++)
		mdio_cli_read_phy(bus, addr, &tbl[addr]);
}

static int mdio_cli_real_addr(const struct mdio_cli_phy *tbl)
{
	int addr;

	if (!tbl[0].found)
		return -1;
	for (addr = 1; addr < MDIO_CLI_ADDR_CNT; addr++)
		if (tbl[addr].found && tbl[addr].id1 == tbl[0].id1 &&
		    tbl[addr].id2 == tbl[0].id2)
			return addr;
	return -1;
}

static const char *const mdio_cli_if_name[] = {
	[AX_ETH_100M] = "RMII",
	[AX_ETH_1G] = "SGMII",
	[AX_ETH_10G] = "XGMII",
};

static void mdio_cli_print_bus_hdr(int bus, const struct mdio_cli_phy *tbl,
				   int real)
{
	const struct ax_phy_desc *desc;
	u32 mask = 0;
	bool first = true;
	int addr;
	u8 speed;

	for (addr = 0; addr < MDIO_CLI_ADDR_CNT; addr++) {
		if (!tbl[addr].found || (addr == 0 && real > 0))
			continue;
		desc = ax_phy_lookup(tbl[addr].id1, tbl[addr].id2, &speed);
		if (desc && speed < ARRAY_SIZE(mdio_cli_if_name))
			mask |= BIT(speed);
	}

	printf("Bus %d (", bus);
	for (speed = 0; speed < ARRAY_SIZE(mdio_cli_if_name); speed++) {
		if (!(mask & BIT(speed)))
			continue;
		printf("%s%s", first ? "" : "/", mdio_cli_if_name[speed]);
		first = false;
	}
	printf("%sClause %d):\n", mask ? ", " : "", bus ? 22 : 45);
}

static int mdio_cli_scan_bus(int bus)
{
	struct mdio_cli_phy tbl[MDIO_CLI_ADDR_CNT];
	const struct ax_phy_desc *desc;
	int addr, real, found = 0;

	mdio_cli_read_bus(bus, tbl);
	real = mdio_cli_real_addr(tbl);
	mdio_cli_print_bus_hdr(bus, tbl, real);

	for (addr = 0; addr < MDIO_CLI_ADDR_CNT; addr++) {
		if (!tbl[addr].found)
			continue;
		desc = ax_phy_lookup(tbl[addr].id1, tbl[addr].id2, NULL);
		printf("  addr 0x%02x: ID1 0x%04x ID2 0x%04x  %s", addr,
		       tbl[addr].id1, tbl[addr].id2,
		       desc ? desc->name : "unknown");
		if (addr == 0 && real > 0) {
			printf(" (broadcast, same PHY as 0x%02x)\n", real);
			continue;
		}
		printf("\n");
		found++;
	}
	if (!found)
		printf("  no PHY found\n");

	return found;
}

static int do_ax_mdio_scan(int argc, char *const argv[])
{
	ulong bus;
	char *endp;
	int found = 0;

	if (argc == 2) {
		for (bus = 0; bus <= MDIO_CLI_BUS_MAX; bus++)
			found += mdio_cli_scan_bus(bus);
		printf("%d PHY(s) found\n", found);
		return CMD_RET_SUCCESS;
	}
	if (argc != 3)
		return CMD_RET_USAGE;

	bus = hextoul(argv[2], &endp);
	if (*endp || bus > MDIO_CLI_BUS_MAX)
		return CMD_RET_USAGE;

	mdio_cli_scan_bus(bus);
	return CMD_RET_SUCCESS;
}

static void mdio_cli_print_sel(void)
{
	const struct ax_speed_desc *sp = NULL;

	if (mdio_sel.desc)
		sp = ax_speed_get(mdio_sel.speed, mdio_sel.bus);

	printf("Selected: bus %d addr 0x%02x  ID1 0x%04x ID2 0x%04x  ",
	       mdio_sel.bus, mdio_sel.addr, mdio_sel.id1, mdio_sel.id2);
	if (mdio_sel.desc)
		printf("%s (%s, Clause %d)\n", mdio_sel.desc->name,
		       sp ? sp->name : "-", mdio_sel.bus ? 22 : 45);
	else
		printf("unknown PHY, generic Clause %d access only\n",
		       mdio_sel.bus ? 22 : 45);
}

static u8 mdio_cli_phy_type(void)
{
	return mdio_sel.desc ? mdio_sel.desc->phy_type : UNKNOWNED_PHY;
}

static bool mdio_cli_is_rmii(void)
{
	return mdio_sel.desc && mdio_sel.speed == AX_ETH_100M;
}

static int mdio_cli_rd(int reg)
{
	return ax_mdio_read(mdio_sel.bus, mdio_sel.addr, MDIO_DEVAD_NONE, reg);
}

static bool mdio_cli_has_page(void)
{
	u8 type = mdio_cli_phy_type();

	return mdio_sel.bus && (type == REALTEK_PHY || type == MARVELL_PHY);
}

static int mdio_cli_wr(int reg, u16 val)
{
	int ret;

	ret = ax_mdio_write(mdio_sel.bus, mdio_sel.addr, MDIO_DEVAD_NONE, reg,
			    val);
	if (!ret && mdio_cli_has_page() && reg == mdio_cli_phy_type())
		mdio_sel.page = val;
	return ret;
}

static void mdio_cli_page(u16 page)
{
	if (mdio_cli_has_page())
		mdio_cli_wr(mdio_cli_phy_type(), page);
}

static int mdio_cli_read_bmcr(void)
{
	mdio_cli_page(0);
	return mdio_cli_rd(MII_BMCR);
}

static int mdio_cli_soft_reset(void)
{
	ulong start;
	int bmcr, ret;

	bmcr = mdio_cli_read_bmcr();
	if (bmcr < 0)
		return bmcr;
	ret = mdio_cli_wr(MII_BMCR, bmcr | BMCR_RESET);
	if (ret)
		return ret;

	start = get_timer(0);
	for (;;) {
		bmcr = mdio_cli_rd(MII_BMCR);
		if (bmcr < 0)
			return bmcr;
		if (!(bmcr & BMCR_RESET))
			return 0;
		if (get_timer(start) > MDIO_CLI_RESET_TIMEOUT_MS) {
			printf("PHY reset timeout\n");
			return -ETIMEDOUT;
		}
		mdelay(1);
	}
}

static int mdio_cli_force_speed(int speed)
{
	int bmcr, ret;

	ret = mdio_cli_soft_reset();
	if (ret)
		return ret;

	bmcr = mdio_cli_rd(MII_BMCR);
	if (bmcr < 0)
		return bmcr;
	bmcr &= ~(BMCR_ANENABLE | BMCR_SPEED100 | BMCR_SPEED1000);
	bmcr |= BMCR_FULLDPLX;
	if (speed == 100)
		bmcr |= BMCR_SPEED100;
	else if (speed == 1000)
		bmcr |= BMCR_SPEED1000;
	ret = mdio_cli_wr(MII_BMCR, bmcr);
	if (ret)
		return ret;

	if (mdio_cli_phy_type() == MARVELL_PHY)
		return mdio_cli_soft_reset();
	return 0;
}

static int mdio_cli_status_speed(int code)
{
	switch (code) {
	case 0:
		return 10;
	case 1:
		return 100;
	case 2:
		return 1000;
	default:
		return 0;
	}
}

static int mdio_cli_get_status(struct mdio_cli_status *st)
{
	u8 type = mdio_cli_phy_type();
	int val;

	memset(st, 0, sizeof(*st));

	if (type == REALTEK_PHY) {
		mdio_cli_page(RTL8211F_PHYSR_PAGE);
		val = mdio_cli_rd(RTL8211F_PHYSR);
		mdio_cli_page(0);
		if (val < 0)
			return val;
		st->raw = val;
		st->link = val & BIT(2);
		st->full = val & BIT(3);
		st->speed = mdio_cli_status_speed((val >> 4) & 0x3);
		return 0;
	}

	if (type == MARVELL_PHY) {
		mdio_cli_page(0);
		val = mdio_cli_rd(M88E1512_COPPER_STATUS);
		if (val < 0)
			return val;
		st->raw = val;
		st->link = val & BIT(10);
		if (val & BIT(11)) {
			st->full = val & BIT(13);
			st->speed = mdio_cli_status_speed((val >> 14) & 0x3);
		}
		return 0;
	}

	if (mdio_cli_is_rmii()) {
		val = mdio_cli_rd(DP83822_PHYSTS);
		if (val < 0)
			return val;
		st->raw = val;
		st->link = val & BIT(0);
		st->full = val & BIT(2);
		st->speed = (val & BIT(1)) ? 10 : 100;
		return 0;
	}

	mdio_cli_rd(MII_BMSR);
	val = mdio_cli_rd(MII_BMSR);
	if (val < 0)
		return val;
	st->raw = val;
	st->link = val & BMSR_LSTATUS;
	return 0;
}

static int mdio_cli_bmcr_speed(int bmcr)
{
	if (bmcr & BMCR_SPEED1000)
		return 1000;
	if (bmcr & BMCR_SPEED100)
		return 100;
	return 10;
}

static void mdio_cli_phy_init(int argc, char *const argv[])
{
	ulong speed;
	char *endp;
	int ret, bmcr;

	if (argc != 3)
		goto usage;
	speed = dectoul(argv[2], &endp);
	if (*endp || (speed != 10 && speed != 100 && speed != 1000))
		goto usage;

	if (!mdio_sel.bus) {
		printf("phy init: Clause 22 PHY only\n");
		return;
	}
	if (mdio_cli_is_rmii() && speed == 1000) {
		printf("%s supports 10/100 only\n", mdio_sel.desc->name);
		return;
	}
	if (speed == 1000)
		printf("Warning: 1000M forced without AN may not link\n");

	ret = mdio_cli_force_speed(speed);
	if (ret) {
		printf("phy init failed (%d)\n", ret);
		return;
	}

	bmcr = mdio_cli_read_bmcr();
	printf("PHY forced to %luM full duplex, AN off (BMCR 0x%04x)\n",
	       speed, bmcr & 0xffff);
	return;

usage:
	printf("Usage: phy init <10|100|1000>\n");
}

static void mdio_cli_phy_status(void)
{
	struct mdio_cli_status st;
	int bmcr, ret;

	if (!mdio_sel.bus) {
		printf("phy status: Clause 22 PHY only\n");
		return;
	}

	bmcr = mdio_cli_read_bmcr();
	if (bmcr < 0) {
		printf("phy status: MDIO read failed (%d)\n", bmcr);
		return;
	}
	if (bmcr & BMCR_ANENABLE)
		printf("Config : AN on (BMCR 0x%04x)\n", bmcr);
	else
		printf("Config : AN off, forced %dM %s duplex (BMCR 0x%04x)\n",
		       mdio_cli_bmcr_speed(bmcr),
		       (bmcr & BMCR_FULLDPLX) ? "full" : "half", bmcr);

	ret = mdio_cli_get_status(&st);
	if (ret) {
		printf("Link   : MDIO read failed (%d)\n", ret);
		return;
	}
	printf("Link   : %s\n", st.link ? "up" : "down");
	if (!st.link)
		return;
	if (st.speed)
		printf("Speed  : %dM %s duplex (status 0x%04x)\n", st.speed,
		       st.full ? "full" : "half", st.raw);
	else
		printf("Speed  : unknown (status 0x%04x)\n", st.raw);
}

static void mdio_cli_phy(int argc, char *const argv[])
{
	if (argc >= 2 && !strcmp(argv[1], "init"))
		mdio_cli_phy_init(argc, argv);
	else if (argc == 2 && !strcmp(argv[1], "status"))
		mdio_cli_phy_status();
	else
		printf("Usage: phy init <10|100|1000> | phy status\n");
}

static bool mdio_cli_hex(const char *str, ulong max, ulong *val)
{
	char *endp;

	*val = hextoul(str, &endp);
	return !*endp && *val <= max;
}

static void mdio_cli_rw_usage(void)
{
	if (mdio_sel.bus)
		printf("Usage: read <reg> | write <reg> <val>  (reg 0..0x1f)\n");
	else
		printf("Usage: read <devad> <reg> | write <devad> <reg> <val>  (devad 0..0x1f, reg 0..0xffff)\n");
}

static void mdio_cli_read(int argc, char *const argv[])
{
	ulong devad, reg;
	int val;

	if (mdio_sel.bus) {
		if (argc != 2 || !mdio_cli_hex(argv[1], 0x1f, &reg))
			goto usage;
		val = mdio_cli_rd(reg);
	} else {
		if (argc != 3 || !mdio_cli_hex(argv[1], 0x1f, &devad) ||
		    !mdio_cli_hex(argv[2], 0xffff, &reg))
			goto usage;
		val = ax_mdio_read(mdio_sel.bus, mdio_sel.addr, devad, reg);
	}

	if (val < 0) {
		printf("MDIO read failed (%d)\n", val);
		return;
	}
	if (mdio_sel.bus)
		printf("reg 0x%lx = 0x%04x\n", reg, val);
	else
		printf("devad 0x%lx reg 0x%lx = 0x%04x\n", devad, reg, val);
	return;

usage:
	mdio_cli_rw_usage();
}

static void mdio_cli_write(int argc, char *const argv[])
{
	ulong devad, reg, val;
	int ret;

	if (mdio_sel.bus) {
		if (argc != 3 || !mdio_cli_hex(argv[1], 0x1f, &reg) ||
		    !mdio_cli_hex(argv[2], 0xffff, &val))
			goto usage;
		ret = mdio_cli_wr(reg, val);
	} else {
		if (argc != 4 || !mdio_cli_hex(argv[1], 0x1f, &devad) ||
		    !mdio_cli_hex(argv[2], 0xffff, &reg) ||
		    !mdio_cli_hex(argv[3], 0xffff, &val))
			goto usage;
		ret = ax_mdio_write(mdio_sel.bus, mdio_sel.addr, devad, reg,
				    val);
	}

	if (ret) {
		printf("MDIO write failed (%d)\n", ret);
		return;
	}
	if (mdio_sel.bus)
		printf("reg 0x%lx <= 0x%04lx\n", reg, val);
	else
		printf("devad 0x%lx reg 0x%lx <= 0x%04lx\n", devad, reg, val);
	return;

usage:
	mdio_cli_rw_usage();
}

static void mdio_cli_page_cmd(int argc, char *const argv[])
{
	ulong page;

	if (!mdio_cli_has_page()) {
		printf("page: not supported on this PHY\n");
		return;
	}
	if (argc == 2) {
		if (!mdio_cli_hex(argv[1], 0xffff, &page)) {
			printf("Usage: page [n]\n");
			return;
		}
		mdio_cli_page(page);
	} else if (argc != 1) {
		printf("Usage: page [n]\n");
		return;
	}
	printf("page 0x%04x\n", mdio_sel.page);
}

static void mdio_cli_mode_help(void)
{
	if (mdio_sel.bus) {
		printf("read <reg>             - read PHY register (hex, current page)\n");
		printf("write <reg> <val>      - write PHY register (hex, current page)\n");
		printf("page [n]               - select/show page (Realtek/Marvell)\n");
	} else {
		printf("read <devad> <reg>     - read Clause 45 register (hex)\n");
		printf("write <devad> <reg> <val> - write Clause 45 register (hex)\n");
	}
	printf("phy init <10|100|1000> - force copper speed, full duplex, AN off\n");
	printf("phy status             - show PHY config, link and speed\n");
	printf("info    - show the selected PHY\n");
	printf("help    - show this help\n");
	printf("exit    - leave MDIO mode (Ctrl+C also exits)\n");
}

static void mdio_cli_mode(void)
{
	char prompt[MDIO_CLI_PROMPT_LEN];
	char *argv[CONFIG_SYS_MAXARGS + 1];
	int argc, len;

	for (;;) {
		if (mdio_sel.page)
			snprintf(prompt, sizeof(prompt), "BUS%d 0x%02x p%04x> ",
				 mdio_sel.bus, mdio_sel.addr, mdio_sel.page);
		else
			snprintf(prompt, sizeof(prompt), "BUS%d 0x%02x> ",
				 mdio_sel.bus, mdio_sel.addr);

		len = cli_readline(prompt);
		if (len < 0)
			break;
		if (len == 0)
			continue;

		argc = cli_simple_parse_line(console_buffer, argv);
		if (argc == 0)
			continue;

		if (!strcmp(argv[0], "exit"))
			break;
		if (!strcmp(argv[0], "read"))
			mdio_cli_read(argc, argv);
		else if (!strcmp(argv[0], "write"))
			mdio_cli_write(argc, argv);
		else if (!strcmp(argv[0], "page"))
			mdio_cli_page_cmd(argc, argv);
		else if (!strcmp(argv[0], "phy"))
			mdio_cli_phy(argc, argv);
		else if (!strcmp(argv[0], "info"))
			mdio_cli_print_sel();
		else if (!strcmp(argv[0], "help"))
			mdio_cli_mode_help();
		else
			printf("Unknown command '%s', type 'help'\n", argv[0]);
	}

	if (mdio_sel.page)
		mdio_cli_page(0);
	mdio_sel.valid = false;
	printf("Leave MDIO mode\n");
}

static int do_ax_mdio_select(int argc, char *const argv[])
{
	struct mdio_cli_phy tbl[MDIO_CLI_ADDR_CNT];
	ulong bus, addr;
	char *endp;
	int real;

	if (argc != 4)
		return CMD_RET_USAGE;

	bus = hextoul(argv[2], &endp);
	if (*endp || bus > MDIO_CLI_BUS_MAX)
		return CMD_RET_USAGE;
	addr = hextoul(argv[3], &endp);
	if (*endp || addr >= MDIO_CLI_ADDR_CNT)
		return CMD_RET_USAGE;

	ax_mdio_reset(bus);
	if (!mdio_cli_read_phy(bus, addr, &tbl[addr])) {
		printf("No PHY at bus %lu addr 0x%02lx\n", bus, addr);
		return CMD_RET_FAILURE;
	}

	mdio_sel.valid = true;
	mdio_sel.bus = bus;
	mdio_sel.addr = addr;
	mdio_sel.devad = mdio_cli_devad(bus);
	mdio_sel.id1 = tbl[addr].id1;
	mdio_sel.id2 = tbl[addr].id2;
	mdio_sel.speed = 0;
	mdio_sel.desc = ax_phy_lookup(mdio_sel.id1, mdio_sel.id2,
				      &mdio_sel.speed);
	mdio_sel.page = 0;
	mdio_cli_page(0);
	mdio_cli_print_sel();

	if (addr == 0) {
		mdio_cli_read_bus(bus, tbl);
		real = mdio_cli_real_addr(tbl);
		if (real > 0)
			printf("Warning: addr 0x00 is the broadcast address, real address is 0x%02x\n",
			       real);
	}

	printf("Enter MDIO mode, type 'help' for commands, 'exit' to leave\n");
	mdio_cli_mode();
	return CMD_RET_SUCCESS;
}

static int do_ax_mdio(struct cmd_tbl *cmdtp, int flag, int argc,
		      char *const argv[])
{
	if (argc < 2)
		return CMD_RET_USAGE;

	if (!strcmp(argv[1], "scan"))
		return do_ax_mdio_scan(argc, argv);
	if (!strcmp(argv[1], "select"))
		return do_ax_mdio_select(argc, argv);

	return CMD_RET_USAGE;
}

U_BOOT_CMD(
	ax_mdio,
	4,
	1,
	do_ax_mdio,
	"Axiado MDIO diagnostic command",
	"scan [bus]\n"
	"    - Scan PHY address 0x00..0x1f on <bus>, all buses if omitted\n"
	"      bus 0 = Clause 45, bus 1..4 = Clause 22\n"
	"ax_mdio select <bus> <addr>\n"
	"    - Select the PHY at <bus> <addr> (hex) and enter MDIO mode\n"
);

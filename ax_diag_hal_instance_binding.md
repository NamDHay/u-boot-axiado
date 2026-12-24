# ax_diag HAL: Per-Instance Vendor Binding

**Scope:** `cmd/diag/hal/*`, `cmd/diag/lib_test/*`, `cmd/diag/Kconfig.*`, `cmd/diag/diag_common.c`
**Goal:** let several vendors of the same IP class run in one image, fix per-bus state leaks, and catch a missing backend at build time, without changing the `ax_<ip>_xxx(bus, …)` calls used by the CLIs.

---

## 1. Problem summary

| # | Today | Effect |
|---|-------|--------|
| P1 | One global ops object per IP class (`struct ax_spi_ops spi`), with a `__weak` default in `ax_<ip>.c` and a strong one in the vendor file | Only one vendor per IP per image. `CDNS_WDT` + `AXIADO_WDT` fail to link with a multiple-definition error. `dwc_qspi.c` cannot be built next to `dwc_spi.c`. |
| P2 | The weak default makes every op NULL → `-ENOSYS` | A missing `CONFIG_<VENDOR>` still builds, and every test fails at runtime with FAIL[38]. |
| P3 | Ops take a `bus` number. The vendor keeps one `static spi_dev` and its own `spi_get_base()` switch. | `cs`/`speed`/`mode` leak between buses. SoC address maps live inside vendor code. |
| P4 | Workarounds: `saradc`/`tsadc` globals with duplicated wrappers; `eth_cli.c` → `&hcp_eth_ops`; `usb_dev_cli.c` → `crg_udc_bm_create()` | The CLI picks the vendor, so a second MAC or UDC means editing the CLI. |
| P5 | Globals named `spi`, `i2c`, `gpio`, `pcie`, …; `enum SPI_MODE_0` | Name clashes with U-Boot (`include/spi.h` `#define SPI_MODE_0`). |
| P6 | Board test data and `CONFIG_NR_CPUS` sit in common code | A second board or the 6-core AX3005 means `#ifdef` edits in common files. |

---

## 2. Target model

```
lib_test/spi_cli.c        ax_spi_xfer(bus, …)               ← unchanged
        │
hal/spi/ax_spi.h/.c       ax_spi_get(bus) → struct ax_spi_ctrl *
        │                   lazy probe, per-instance priv
        │
hal/base/<soc>/spi_map.c  AX_SPI_DESC(bus, base, pinmux, &vendor_driver)
        │                   (linker list: one entry per controller)
        │
hal/spi/dwc_spi.c         const struct ax_spi_driver dwc_spi_driver
hal/spi/dwc_qspi.c        const struct ax_spi_driver dwc_qspi_driver
```

Three objects, each with one job:

| Object | Lifetime | Owner | Holds |
|--------|----------|-------|-------|
| `struct ax_<ip>_driver` | `const`, one per vendor | vendor `.c` | name, ops, `priv_size` |
| `struct ax_<ip>_desc` | `const`, one per controller | SoC map `.c` | bus id, base, pinmux name, clock, `&driver` |
| `struct ax_<ip>_ctrl` | runtime, one per controller | `ax_<ip>.c` | desc, mapped base, `priv`, probed flag |

Rules:
- Vendors **never** know bus numbers or SoC addresses. They only receive a `ctrl`.
- SoC maps **never** contain logic. They are data only.
- No `__weak` objects. A map entry that names a driver which isn't built is a **link error**, and a bus with no map entry is a clear `-ENODEV` at runtime.
- All public symbols and enums use the `ax_` / `AX_` prefix.

This is a small, device-tree-free version of DM's uclass/driver/udevice model: it gives per-instance binding while keeping bare-metal determinism.

---

## 3. Reference implementation: SPI

### 3.1 `hal/spi/ax_spi.h`

```c
/* SPDX-License-Identifier: GPL-2.0+ */
#ifndef __AX_SPI_H
#define __AX_SPI_H

#include <dm.h>
#include <linker_lists.h>
#include <linux/errno.h>
#include <linux/types.h>

enum ax_spi_mode {			/* was SPI_MODE_x: clashed with <spi.h> */
	AX_SPI_MODE_0 = 0,		/* CPOL=0 CPHA=0 */
	AX_SPI_MODE_1,			/* CPOL=0 CPHA=1 */
	AX_SPI_MODE_2,			/* CPOL=1 CPHA=0 */
	AX_SPI_MODE_3,			/* CPOL=1 CPHA=1 */
	AX_SPI_MODE_INVALID,
};

struct ax_spi_ctrl;

/* Vendor backend. Every op receives the instance, never a bus number. */
struct ax_spi_ops {
	int (*probe)(struct ax_spi_ctrl *c);		/* once, on first use */
	int (*init)(struct ax_spi_ctrl *c);		/* (re)initialise HW */
	int (*set_speed)(struct ax_spi_ctrl *c, uint hz);
	int (*set_cs)(struct ax_spi_ctrl *c, uint cs);
	int (*set_mode)(struct ax_spi_ctrl *c, enum ax_spi_mode mode);
	int (*xfer)(struct ax_spi_ctrl *c, uint tx_len, const void *dout,
		    uint rx_len, void *din);
	void (*remove)(struct ax_spi_ctrl *c);		/* optional */
};

struct ax_spi_driver {
	const char *name;			/* "dwc-ssi", "dwc-qspi", … */
	const struct ax_spi_ops *ops;
	size_t priv_size;			/* allocated per instance */
};

/* One per controller instance, from the SoC map (data only) */
struct ax_spi_desc {
	uint bus;
	phys_addr_t base;
	const char *pinmux;			/* name for ax_pinmux_set_state() */
	u32 ref_clk_hz;
	const struct ax_spi_driver *drv;
};

/* Runtime instance */
struct ax_spi_ctrl {
	const struct ax_spi_desc *desc;
	void __iomem *base;
	void *priv;				/* vendor state: cs/speed/mode/fifo */
	bool probed;
};

#define AX_SPI_DESC(_bus, _base, _pinmux, _clk, _drv)			\
	ll_entry_declare(struct ax_spi_desc, spi_##_bus, ax_spi_desc) = { \
		.bus = (_bus), .base = (_base), .pinmux = (_pinmux),	\
		.ref_clk_hz = (_clk), .drv = (_drv),			\
	}

struct ax_spi_ctrl *ax_spi_get(uint bus);	/* NULL: no controller/driver */
int ax_spi_list(void);				/* print bus → driver map */

/* ---- Public API: same signatures as today, so CLIs are untouched ---- */

#define AX_SPI_CALL(bus, op, ...)					\
({									\
	struct ax_spi_ctrl *__c = ax_spi_get(bus);			\
	int __r = -ENODEV;						\
	if (__c)							\
		__r = __c->desc->drv->ops->op ?				\
		      __c->desc->drv->ops->op(__c, ##__VA_ARGS__) : -ENOSYS; \
	__r;								\
})

static inline int ax_spi_init(uint bus)
{ return AX_SPI_CALL(bus, init); }
static inline int ax_spi_set_speed(uint bus, uint hz)
{ return AX_SPI_CALL(bus, set_speed, hz); }
static inline int ax_spi_set_cs(uint bus, uint cs)
{ return AX_SPI_CALL(bus, set_cs, cs); }
static inline int ax_spi_set_mode(uint bus, uint mode)
{ return AX_SPI_CALL(bus, set_mode, (enum ax_spi_mode)mode); }
static inline int ax_spi_xfer(uint bus, uint tx_len, const void *dout,
			      uint rx_len, void *din)
{ return AX_SPI_CALL(bus, xfer, tx_len, dout, rx_len, din); }

#endif /* __AX_SPI_H */
```

Error semantics:
- `-ENODEV`: no map entry for this bus (wrong bus number, or the IP isn't on this SoC).
- `-ENOSYS`: the driver is bound but doesn't implement this op (optional feature).
- Anything else: the vendor's own error (`-AX_SPI_ERR_*`), passed through.

### 3.2 `hal/spi/ax_spi.c` (core, vendor-neutral)

```c
// SPDX-License-Identifier: GPL-2.0+
#include <dm.h>
#include <malloc.h>
#include <stdio.h>
#include <asm/io.h>
#include "ax_pinmux.h"
#include "ax_spi.h"

#define AX_SPI_MAX_BUS	8

static struct ax_spi_ctrl ax_spi_ctrls[AX_SPI_MAX_BUS];

static const struct ax_spi_desc *ax_spi_find_desc(uint bus)
{
	const struct ax_spi_desc *d =
		ll_entry_start(struct ax_spi_desc, ax_spi_desc);
	int i, n = ll_entry_count(struct ax_spi_desc, ax_spi_desc);

	for (i = 0; i < n; i++, d++)
		if (d->bus == bus)
			return d;
	return NULL;
}

struct ax_spi_ctrl *ax_spi_get(uint bus)
{
	const struct ax_spi_desc *d;
	struct ax_spi_ctrl *c;
	int ret;

	if (bus >= AX_SPI_MAX_BUS)
		return NULL;

	c = &ax_spi_ctrls[bus];
	if (c->probed)
		return c;

	d = ax_spi_find_desc(bus);
	if (!d || !d->drv || !d->drv->ops)
		return NULL;

	c->desc = d;
	c->base = map_sysmem(d->base, 0);
	c->priv = NULL;
	if (d->drv->priv_size) {
		c->priv = calloc(1, d->drv->priv_size);
		if (!c->priv)
			return NULL;
	}

	if (d->pinmux)
		ax_pinmux_set_state(d->pinmux);

	if (d->drv->ops->probe) {
		ret = d->drv->ops->probe(c);
		if (ret) {
			printf("SPI%u: %s probe failed (%d)\n",
			       bus, d->drv->name, ret);
			free(c->priv);
			c->priv = NULL;
			return NULL;
		}
	}

	c->probed = true;
	return c;
}

int ax_spi_list(void)
{
	const struct ax_spi_desc *d =
		ll_entry_start(struct ax_spi_desc, ax_spi_desc);
	int i, n = ll_entry_count(struct ax_spi_desc, ax_spi_desc);

	for (i = 0; i < n; i++, d++)
		printf("SPI%u  %-10s base=0x%llx  %s\n", d->bus, d->drv->name,
		       (unsigned long long)d->base,
		       ax_spi_ctrls[d->bus].probed ? "probed" : "-");
	return 0;
}
```

### 3.3 Vendor backend: `hal/spi/dwc_spi.c` (shape only)

```c
#include <dm.h>
#include <asm/io.h>
#include "ax_spi.h"
#include "dwc_spi.h"
#include "dwc_spi_regs.h"

struct dwc_spi_priv {			/* replaces: static struct spi_ctrl_t spi_dev */
	u32 chipsel;
	u32 speed;
	u8  mode;
	u32 fifo_len;
	u8  txbuf[TX_FIFO_SZ] __aligned(4);
	u8  rxbuf[RX_FIFO_SZ] __aligned(4);
};

static int dwc_spi_probe(struct ax_spi_ctrl *c)
{
	struct dwc_spi_priv *p = c->priv;
	u32 v = readl(c->base + SSIC_VERSION_ID);

	log_debug("SPI%u: DW SSI %c.%c%c%c\n", c->desc->bus,
		  v >> 24, v >> 16, v >> 8, v);
	p->fifo_len = dwc_spi_detect_fifo(c->base);
	return 0;
}

static int dwc_spi_xfer(struct ax_spi_ctrl *c, uint tx_len, const void *dout,
			uint rx_len, void *din)
{
	return dwc_spi_do_xfer(c->base, c->priv, dout, tx_len, din, rx_len);
}

/* … init / set_speed (uses c->desc->ref_clk_hz) / set_cs / set_mode … */

static const struct ax_spi_ops dwc_spi_ops = {
	.probe     = dwc_spi_probe,
	.init      = dwc_spi_init,
	.set_speed = dwc_spi_set_speed,
	.set_cs    = dwc_spi_set_cs,
	.set_mode  = dwc_spi_set_mode,
	.xfer      = dwc_spi_xfer,
};

const struct ax_spi_driver dwc_spi_driver = {
	.name      = "dwc-ssi",
	.ops       = &dwc_spi_ops,
	.priv_size = sizeof(struct dwc_spi_priv),
};
```

What goes away from the vendor: `spi_get_base()`, the `bus == 4` hole, `ax_pinmux_set_state()`, the `static spi_dev`, `printf` banners, and the global `spi` symbol.

`dwc_spi.h` exports only `extern const struct ax_spi_driver dwc_spi_driver;`.

### 3.4 SoC map: `hal/base/Ultra/spi_map.c`

```c
// SPDX-License-Identifier: GPL-2.0+
#include <dm.h>
#include "ax_diag.h"
#include "ax_spi.h"
#include "dwc_spi.h"
#include "dwc_qspi.h"

#define SSI_CLK		200000000

AX_SPI_DESC(0, AX3000_CSR_BASE_ADRS_SPI_0, "SPI0", SSI_CLK, &dwc_spi_driver);
AX_SPI_DESC(1, AX3000_CSR_BASE_ADRS_SPI_1, "SPI1", SSI_CLK, &dwc_spi_driver);
AX_SPI_DESC(2, AX3000_CSR_BASE_ADRS_SPI_2, "SPI2", SSI_CLK, &dwc_spi_driver);
AX_SPI_DESC(3, AX3000_CSR_BASE_ADRS_SPI_3, "SPI3", SSI_CLK, &dwc_spi_driver);
AX_SPI_DESC(4, AX3000_CSR_BASE_ADRS_QSPI,  "QSPI", SSI_CLK, &dwc_qspi_driver); /* different vendor, same image */
AX_SPI_DESC(5, AX3000_CSR_BASE_ADRS_SPI_5, "SPI5", SSI_CLK, &dwc_spi_driver);
AX_SPI_DESC(6, AX3000_CSR_BASE_ADRS_SPI_6, "SPI6", SSI_CLK, &dwc_spi_driver);
```

A new SoC = a new map file. A new vendor on some buses = change those lines. No driver or CLI edits.

> Optional variant: if a board must be able to build without one of the drivers, wrap its lines in `#if IS_ENABLED(CONFIG_DWC_QSPI)`. Those buses then return `-ENODEV` instead of failing to link. Prefer the unconditional form plus Kconfig defaults (§5), so a misconfiguration fails at build time.

---

## 4. Applying the pattern to the other classes

| Class | Change | Notes |
|-------|--------|-------|
| WDT | `ax_wdt_desc` per watchdog: `{id, base, irq, &cdns_wdt_driver}` and `{id, base, irq, &axiado_wdt_driver}` | Both vendors can now be built and tested. `ax_wdt_start(u64)` → `ax_wdt_start(id, u64)`, or keep the old one as `id = 0`. |
| I2C / I3C | `ax_i2c_desc` / `ax_i3c_desc` per bus | `ax_i2c_client` stays as is and is already right. Its `bus` now resolves through `ax_i2c_get()`. |
| ADC | One class `ax_adc` with instances `AX_ADC_SAR` and `AX_ADC_TS` | Delete the duplicated `saradc`/`tsadc` globals. Keep `ax_saradc_*()` / `ax_tsadc_*()` as one-line inline aliases so the CLIs don't change. |
| GPIO, PWM, RTC, UART, SGPIO, MBOX, LTPI, MMU, TPM, EMMC, PCIe | Same desc/driver/ctrl triple | Mechanical port. |
| HDMI | Three classes (`lcdc`, `phy`, `bridge`), each with a desc; a pipeline desc ties them together | `{ .lcdc = 0, .phy = 0, .bridge = 0 /* or AX_NONE */ }` replaces "empty bridge ops". |
| Ethernet | Already instance-based (`net_dev->ops`). Add `ax_eth_get(port)` driven by `ax_eth_desc` | Remove `&hcp_eth_ops` and the `hcp_main.h`/`eip197.h` includes from `eth_cli.c`. Delete the dead `__weak eth`. EIP197-specific commands move to a separate `hcp_cli.c` that is explicitly vendor-bound. |
| USB device | Already instance-based (`ax_usb_dev`). Add `ax_usb_dev_get(id)` driven by a desc whose driver has a `create(base, speed)` hook | `usb_dev_cli.c` stops calling `crg_udc_bm_create()`. |
| Pinmux | Stays a single SoC-level service (one instance per SoC is correct) | Rename the global `pinmux` → `ax_pinmux_ops_soc`, or use the same desc pattern with one entry. |

### Optional: cut the boilerplate

Once two or three classes are ported, the `_desc`/`_driver`/`_ctrl` + `ax_<ip>_get()` + `AX_<IP>_CALL` set is identical apart from type names. It can be generated with one macro header (`ax_hal_class.h`: `AX_HAL_CLASS_DECLARE(spi, …)` / `AX_HAL_CLASS_DEFINE(spi)`). Do this **after** the manual SPI and WDT ports, so the macro follows working code.

---

## 5. Build system

### 5.1 `Kconfig.vendor`

```kconfig
config DWC_SPI
	bool "DesignWare SSI (SPI master) backend"
	depends on CMD_AX_DIAG && CMD_AX_SPI
	default y if AXIADO_AX3005

config DWC_QSPI
	bool "DesignWare QSPI backend"
	depends on CMD_AX_DIAG && CMD_AX_SPI
	default y if AXIADO_AX3005

config CDNS_WDT
	bool "Cadence WDT backend"
	depends on CMD_AX_DIAG && CMD_AX_WDT

config AXIADO_WDT
	bool "Axiado WDT backend"
	depends on CMD_AX_DIAG && CMD_AX_WDT
	default y if ARCH_AXIADO
```

- Every vendor option depends on its `CMD_AX_<IP>` and has a SoC default.
- **No `choice`.** Several vendors of one class are now allowed to coexist.
- Delete options that have no source (`DB_SPI`) until a driver lands.
- Fix the copy-paste prompts (`CMD_AX_LTPI`, `CMD_AX_E1000`).

### 5.2 `hal/Makefile`

```make
diag-soc-$(CONFIG_AXIADO_AX3000) := A0
diag-soc-$(CONFIG_AXIADO_AX3005) := Ultra
diag-soc-$(CONFIG_TARGET_MK)     := mK        # mK also sets AX3005; last wins

obj-$(CONFIG_CMD_AX_SPI) += spi/ax_spi.o base/$(diag-soc-y)/spi_map.o
obj-$(CONFIG_DWC_SPI)    += spi/dwc_spi.o
obj-$(CONFIG_DWC_QSPI)   += spi/dwc_qspi.o

obj-$(CONFIG_CMD_AX_WDT) += wdt/ax_wdt.o base/$(diag-soc-y)/wdt_map.o
obj-$(CONFIG_CDNS_WDT)   += wdt/cdns_wdt.o
obj-$(CONFIG_AXIADO_WDT) += wdt/axiado_wdt.o
```

- Core objects are built only when the command is enabled (`obj-$(CONFIG_CMD_AX_<IP>)`, not `obj-y`).
- Remove the double/unconditional `jtag/axiado_jtag.o` lines and keep one `obj-$(CONFIG_AXIADO_JTAG)`.
- Replace the `-I $(shell find …)` include list with an explicit, short list:
  `-I$(src) -I$(src)/hal/<ip> …`, or include headers with their path (`"spi/ax_spi.h"`) so two vendors' `regs.h` cannot shadow each other.

---

## 6. Board data out of common code

| Today | Proposed |
|-------|----------|
| `diag_list[]` in `diag_common.c` with `#ifdef CONFIG_CMD_AX_*` and board-specific numbers (I2C bus 16, `0x4e`, `0x90000000`) | `diag_common.c` keeps only the runner. Test tables move to `boards/diag_<board>.c`, chosen in the Makefile by target (`obj-$(CONFIG_TARGET_SCM3005) += boards/diag_scm3005.o`). |
| `#define CONFIG_NR_CPUS 4` in `ax_diag.h` | Never define `CONFIG_*` outside Kconfig. Add `config AX_DIAG_NR_CPUS int` with per-SoC defaults (AX3005 = 6 after the bring-up), or count cores at runtime (MPIDR / spin-table / FDT `cpus` node). |

The runner can then accept tables registered through a linker list (`ll_entry_declare(struct diag_test, …, ax_diag_tests)`). Each board file adds its entries, and `diag_common.c` has no `#ifdef`s.

---

## 7. Conventions

- **Names:** every global and enum has the `ax_` / `AX_` prefix. The only non-static vendor symbol is `const struct ax_<ip>_driver <vendor>_driver`.
- **No `__weak` data objects** anywhere in the HAL.
- **Return codes:** `0`, or a negative `-AX_<IP>_ERR_*` / `-E*`. Vendors don't `printf` on errors; the CLI reports them once via `ax_cmd_ret()`. Use `log_debug()` for driver tracing.
- **Includes:** first `<dm.h>`, never `common.h`.
- **State:** all vendor runtime state lives in `ctrl->priv`. No file-scope mutable state in vendor files, except tables of constants.
- **Resources:** base address, clock, pinmux, IRQ and reset come from the desc, never from vendor code.

---

## 8. Checklists

### Adding a new IP class
1. `hal/<ip>/ax_<ip>.h`: ops, driver, desc, ctrl, `AX_<IP>_DESC`, public API.
2. `hal/<ip>/ax_<ip>.c`: `ax_<ip>_get()` / `ax_<ip>_list()`, copied from SPI or generated by the macro.
3. `hal/base/<soc>/<ip>_map.c`: one `AX_<IP>_DESC` per controller, per SoC.
4. Vendor `.c` exporting `<vendor>_driver`.
5. `lib_test/<ip>/<ip>_cli.c`: calls only `ax_<ip>_*()`, plus a `list` sub-command.
6. Kconfig: `CMD_AX_<IP>` + vendor option(s). Makefile: core + map + vendor.
7. Board test entries in `boards/diag_<board>.c`.

### Adding a new vendor to an existing class
1. Vendor `.c` + private header exporting `<vendor>_driver`.
2. Kconfig option (`depends on CMD_AX_<IP>`, SoC default) and a Makefile line.
3. Change the relevant lines in `hal/base/<soc>/<ip>_map.c`.
4. **No changes** to `ax_<ip>.[ch]`, the CLI, or other vendors.

### Running several vendors of one class
- They need nothing beyond the map: each bus binds its own driver, each instance has its own `priv`, and there are no shared symbols.

---

## 9. Migration plan

| Step | Work | Exit check |
|------|------|------------|
| 1 | SPI pilot: core + Ultra/mK/A0 maps + `dwc_spi` port; build `dwc_qspi` against the new ops | `ax_spi list` shows DW and QSPI; existing `ax_spi` tests pass unchanged |
| 2 | WDT: both Cadence and Axiado built in one image | Link succeeds with both enabled; each fires on its own instance |
| 3 | ADC: merge `saradc`/`tsadc` into one class with alias wrappers | `ax_saradc` / `ax_tsadc` tests pass unchanged |
| 4 | I2C, I3C, GPIO (needed by ANX7688), then the remaining simple classes | `ax_hdmi bist` still passes through the bridge |
| 5 | Ethernet, USB device: add `_get()` lookups, remove vendor binding from the CLIs | `eth_cli.c` / `usb_dev_cli.c` include no vendor headers |
| 6 | Board tables + `AX_DIAG_NR_CPUS`; Makefile include-path cleanup | `diag_common.c` has no `#ifdef CONFIG_CMD_AX_*`; no `CONFIG_*` defines outside Kconfig |
| 7 | Optional: `ax_hal_class.h` macro to remove the remaining boilerplate | Diff of the generated code vs the step 1–5 code is empty |

Each step is a self-contained commit that keeps every existing `ax_diag run` test passing.

---

## 10. Tests for the framework itself

- **Coexistence build:** a `defconfig` fragment with every vendor option of each class enabled must link.
- **Missing driver:** remove `CONFIG_DWC_SPI` while the map still names it → link error naming `dwc_spi_driver`.
- **Unmapped bus:** `ax_spi xfer 7 …` → `-ENODEV`, reported as "SPI7: no controller".
- **Isolation:** set SPI1 to mode 3 / 1 MHz / CS1, then run a flash read on SPI0 at mode 0 / 25 MHz. SPI0's registers must be unaffected (this regression test targets the old `static spi_dev` bug).
- **Re-probe after abort:** abort a test with Ctrl+C mid-transfer, then `ax_spi init <bus>` must bring the instance back without a reset.

---

## 11. Trade-offs

| Choice | Why | Cost |
|--------|-----|------|
| Linker lists instead of DM + device tree | Keeps diag independent of DT and of the production drivers' state; uses an existing U-Boot mechanism | Resources are duplicated in the maps and the DT |
| Lazy probe in `_get()` | No init-order dependencies; unused IPs are never touched | The first call per bus is slower and can fail; the CLI must report it |
| `calloc` for `priv` | Size is known only per driver | Needs malloc. A static pool sized by `AX_<IP>_MAX` is an alternative if the diag must run before relocation |
| Keep `bus`-number API | No CLI churn during migration | One lookup per call (negligible: one array index after probe) |

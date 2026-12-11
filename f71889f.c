/*-
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Program:   f71889f
 * File:      f71889f.c
 * Created:   2026-12-04
 *
 * Copyright (C) 2026 Dmitriy Eliseev
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * f71889f - hardware monitor driver for the Fintek F71889F Super I/O chip.
 *
 * Exposes temperatures, voltages and fan speeds through sysctl:
 *
 *   dev.f71889f.0.temp0..2     temperature, deci-Kelvin ("IK"; sysctl prints C)
 *                              reads fail with EIO if the value is outside
 *                              -40..125 C (open or broken sensor)
 *   dev.f71889f.0.in0..8       voltage in mV (after inN_mult scaling)
 *   dev.f71889f.0.in0_mult..8  scale factor in 1/1000 units (RW, 1..100000)
 *   dev.f71889f.0.fan0..2      fan speed in RPM (0 = stopped / not connected)
 *   dev.f71889f.0.reg_index    HWM register index for raw access (RW)
 *   dev.f71889f.0.reg_value    value of the HWM register selected above (RO)
 *
 * Board profiles:
 *   The chip does not know what is wired to its pins, so the default scale
 *   factors and the sensor descriptions come from a per-board profile that is
 *   selected from the SMBIOS baseboard maker/product (kenv smbios.planar.*).
 *   On an unknown board all voltages are raw (8 mV per LSB, factor 1000) and
 *   have to be calibrated by hand through inN_mult.
 *
 * Detection (Fintek config mode, see superiotool output):
 *   - config index/data port 0x4e/0x4f (or 0x2e/0x2f)
 *   - unlock: write 0x87 twice to the index port, lock: write 0xAA
 *   - reg 0x20/0x21 = chip ID (0x0723 for F71889F)
 *   - reg 0x23/0x24 = vendor ID (0x1934, superiotool prints it byte-swapped)
 *   - LDN 0x04 = hardware monitor; reg 0x30 = enable, reg 0x60/0x61 = base
 *   - HWM registers: index port = base + 5, data port = base + 6
 *
 * Temperature thresholds (optional, off by default):
 *   dev.f71889f.0.tempN_warn / tempN_crit   thresholds, "IK" (set with e.g.
 *                              sysctl dev.f71889f.0.temp0_warn=60C), 0C = off
 *   hw.f71889f.tempN_warn / tempN_crit      loader tunables, whole degrees C
 *   The temperatures are polled every 5 s. When a sensor crosses a threshold
 *   (3 C hysteresis on the way down) the driver logs it and sends a devd
 *   event: system HW, subsystem f71889f, type TEMP_WARN / TEMP_CRIT /
 *   TEMP_OK, data "unit=0 sensor=tempN temp=C warn=C crit=C". TEMP_CRIT is
 *   repeated every 30 s while the sensor stays above the critical threshold.
 *   The driver never shuts the machine down itself; see devd/f71889f.conf.
 *
 * Fan alarms:
 *   dev.f71889f.0.fanN_min       alarm below this many RPM, 0 = off
 *   dev.f71889f.0.fanN_required  1 = this fan must always run: a stopped fan
 *                                alarms even with fanN_min = 0
 *   hw.f71889f.fanN_min / fanN_required   loader tunables
 *   Polled every 5 s; a fan has to be low for two polls in a row (10 s).
 *   devd events: HW / f71889f / FAN_LOW and FAN_OK, data
 *   "unit=0 sensor=fanN rpm=R min=M required=0|1"; FAN_LOW repeats every 30 s.
 *   The board profile says which fan is required (the CPU fan on the MSI
 *   G41M-P33). Any other fan may be absent, so it is only watched when
 *   fanN_min is set and only after it has been seen spinning once since the
 *   driver attached; a header with no fan never alarms.
 *
 * Voltage alarms:
 *   dev.f71889f.0.inN_min / inN_max   alarm below / above this many mV (after
 *                                inN_mult scaling), 0 = off
 *   hw.f71889f.inN_min / inN_max      loader tunables (0 also switches off a
 *                                limit that the board profile sets)
 *   The board profile may set default limits (MSI G41M-P33: +-10 % on +3.3V,
 *   +12V and +5V). Polled every 5 s, two polls in a row (10 s) before an
 *   alarm; it ends when the voltage is back inside by 1 % or one ADC step.
 *   devd events: HW / f71889f / VOLT_LOW, VOLT_HIGH and VOLT_OK, data
 *   "unit=0 sensor=inN mv=V min=M max=X"; the first two repeat every 30 s.
 *
 * Invalid temperature readings (outside -40..125 C) while a threshold is set
 * send one TEMP_FAIL event, data "unit=0 sensor=tempN", per episode.
 *
 * A temperature must stay at a higher level for two polls in a row before
 * TEMP_WARN / TEMP_CRIT is sent (one bad sample cannot power the machine off
 * through the devd rule); going down is immediate. After resume from sleep no
 * alarm is judged for RESUME_GRACE_POLLS polls and all counters start over.
 * If the monitor does not answer after resume the driver sends MONITOR_FAIL
 * ("unit=0") once and stops monitoring until the module is reloaded.
 *
 * Watchdog (optional, off by default):
 *   Set hw.f71889f.wdt_enable=1 in /boot/loader.conf (or with kenv before
 *   kldload) to register the chip's watchdog with watchdog(4); then
 *   watchdogd_enable="YES" in rc.conf is all that is needed. The output is a
 *   125 ms low-active pulse on WDTRST# (ball 40), as in the Linux f71808e_wdt
 *   driver. A LEVEL output must never be used: on the MSI G41M-P33 it holds
 *   the board in reset and only unplugging the power cord frees it.
 *   Verified on the MSI G41M-P33 Combo only; on any other board it needs
 *   hw.f71889f.wdt_enable=2 because the pin may be wired to something else.
 *   The timer is stopped (and pin 40 given back to GPIO12) on shutdown,
 *   suspend, detach and when watchdogd disarms it; if the previous boot ended
 *   with a watchdog reset the driver says so and clears the flag.
 *
 * Suspend/resume:
 *   Reads are refused while suspended. On resume the driver checks that the
 *   hardware monitor LDN is still enabled at the same base address and
 *   restores it if the firmware left it reset.
 */

#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kernel.h>
#include <sys/module.h>
#include <sys/bus.h>
#include <sys/lock.h>
#include <sys/mutex.h>
#include <sys/rman.h>
#include <sys/sysctl.h>
#include <sys/callout.h>
#include <sys/eventhandler.h>
#include <sys/watchdog.h>

#include <machine/bus.h>
#include <machine/resource.h>
#include <machine/cpufunc.h>

#include <isa/isavar.h>

/* ---- Super I/O configuration space ------------------------------------ */
#define	SIO_UNLOCK_KEY		0x87
#define	SIO_LOCK_KEY		0xAA
#define	SIO_REG_LDSEL		0x07
#define	SIO_REG_DEVID		0x20	/* 16 bit, MSB first */
#define	SIO_REG_VENDID		0x23	/* 16 bit, MSB first */
#define	SIO_REG_ENABLE		0x30
#define	SIO_REG_BASE		0x60	/* 16 bit, MSB first */
#define	SIO_LDN_HWM		0x04
#define	SIO_LDN_WDT		0x07
#define	SIO_REG_MF2		0x2b	/* bits 5:4: 00 WDTRST#, 11 GPIO12 */
#define	MF2_WDT_MASK		0x30

/* Watchdog, LDN 07 (datasheet V0.28P). */
#define	WDT_REG_OUT		0xf0
#define	WDT_OUT_EN		0x80	/* WDOUT_EN */
#define	WDT_REG_CONF		0xf5
#define	WDT_CONF_STS		0x40	/* timeout seen, write 1 to clear */
#define	WDT_CONF_EN		0x20	/* counting */
#define	WDT_CONF_PULSE		0x10	/* 1 = pulse, 0 = level (never use) */
#define	WDT_CONF_UNIT		0x08	/* 1 = minutes */
#define	WDT_PSW_125MS		0x02	/* pulse width bits 1:0 */
#define	WDT_REG_TIME		0xf6
#define	WDT_MAX_COUNT		255

#define	FINTEK_VENDOR_ID	0x1934
#define	F71889F_CHIP_ID		0x0723

/* Hardware monitor ID registers (datasheet 7.5.87 - 7.5.90). */
#define	HM_REG_CHIP_ID1		0x5a	/* reads 0x03 */
#define	HM_REG_CHIP_ID2		0x5b	/* reads 0x04 */
#define	HM_REG_VENDOR_ID1	0x5d	/* reads 0x19 */
#define	HM_REG_VENDOR_ID2	0x5e	/* reads 0x34 */

/* ---- Hardware monitor registers --------------------------------------- */
#define	HWM_ADDR_OFFSET		5
#define	HWM_DATA_OFFSET		6
#define	HWM_REGION_LEN		8

#define	F71889F_NIN		9
#define	F71889F_NTEMP		3
#define	F71889F_NFAN		3

#define	REG_IN(n)		(0x20 + (n))		/* 8 mV / LSB */
#define	REG_TEMP(n)		(0x72 + 2 * (n))	/* signed degC */
#define	REG_FAN(n)		(0xA0 + 16 * (n))	/* 16 bit, MSB first */

#define	IN_LSB_MV		8
#define	IN_MULT_MIN		1
#define	IN_MULT_MAX		100000			/* x100 */
#define	FAN_CLOCK		1500000
#define	TEMP_ZEROC_DK		2731			/* 0 C in dK */
#define	TEMP_MIN_C		(-40)			/* below: fault */
#define	TEMP_MAX_C		125

/* Temperature thresholds */
#define	THR_POLL_SECS		5
#define	THR_HYST_C		3
#define	THR_CRIT_REPEAT		6		/* polls: 30 s */

/* Fan alarms */
#define	FAN_DEBOUNCE		2		/* polls below limit in a row */
#define	FAN_HYST_RPM		50
#define	FAN_MIN_MAX		30000
#define	THR_OFF			0

/* Voltage alarms (limits in mV after the scale factor, 0 = off) */
#define	IN_LIMIT_MAX		300000
#define	IN_DEBOUNCE		2		/* polls off limits in a row */
#define	IN_LEVEL_OK		0
#define	IN_LEVEL_LOW		1
#define	IN_LEVEL_HIGH		2
#define	TEMP_LEVEL_OK		0
#define	TEMP_LEVEL_WARN		1
#define	TEMP_LEVEL_CRIT		2

/* A temperature must be at a higher level for this many polls in a row. */
#define	TEMP_DEBOUNCE		2

/* Polls after resume during which no alarm is judged (sensors settle). */
#define	RESUME_GRACE_POLLS	3

/* Marks a tunable that was not set. */
#define	TUN_UNSET		0x7fffffff

/* The Super I/O may need a moment to answer after resume. */
#define	RESUME_TRIES		5
#define	RESUME_RETRY_US		20000

/* ---- Board profiles --------------------------------------------------- */
struct f71889f_board {
	const char	*name;
	int		wdt_verified;	/* WDTRST# reset tested on this board */
	const char	*maker;		/* SMBIOS maker, exact match */
	const char	*product;	/* SMBIOS product, prefix match */
	u_int		in_mult[F71889F_NIN];	/* 1/1000 units */
	const char	*in_desc[F71889F_NIN];
	const char	*temp_desc[F71889F_NTEMP];
	const char	*fan_desc[F71889F_NFAN];
	int		fan_required[F71889F_NFAN];	/* must always spin */
	u_int		in_min[F71889F_NIN];	/* default, mV, 0 = off */
	u_int		in_max[F71889F_NIN];
};

/*
 * MSI G41M-P33 Combo (MS-7592), checked against the BIOS H/W Monitor page:
 *   fan0 = CPU FAN, fan1 = SYS FAN 2, fan2 = SYS FAN 1
 *   temp2 = System (matches BIOS). temp0 (T1, read from the D1+ diode,
 *   reg 0x7F = 0) and temp1 (T2) both follow CPU load. Measured against
 *   coretemp (4 cores, 90 s of load): temp0 gains 4 C within 3 s and has a
 *   correlation of 0.96 with the core mean, temp1 gains 0 C within 3 s and
 *   correlates 0.82, so temp0 is the sensor closest to the die. It reads
 *   about 9-13 C below coretemp. The BIOS "CPU Temperature" is most
 *   likely temp0 too: a minute after a 5 min load it read 36 C while T1 was
 *   35 C and T2 was 46 C (T2 cools slowly), and AIDA64 calls TMPIN0 "CPU".
 *   in0 = VCC3V (x2: internal 150k/150k divider, per datasheet),
 *   in1 = VIN1 (Vcore), in2 = +12V (x11), in3 = +5V (x5.255),
 *   in7 = VSB3V and in8 = VBAT (x2, internal dividers),
 *   in4..in6 = VIN4..VIN6, wiring unknown and left raw.
 *   Checked on 2026-12-08 against the BIOS H/W Monitor page, AIDA64 6.88 and
 *   CPUID HWMonitor 1.55 (Windows PE): in0, in1, in2, in3, in7 and in8 agree
 *   within one ADC step (16 mV on in0, 42 mV on in3, 88 mV on in2), fans
 *   agree within 1 %. AIDA64 and the BIOS use the same x2 / x11 / x5.255
 *   factors and ignore in4..in6; HWMonitor's generic table calls in4 "+5V" and
 *   in5 "+12V" and gets 3.83 V and 6.51 V, which shows that its mapping does
 *   not fit this board. AIDA64 calls temp0 (TMPIN0) "CPU" and temp2
 *   "Motherboard".
 *   The chip's own VINx dividers (regs 0x0E/0x0F) are all x1 on this board,
 *   so the factors above come from the board's resistors only.
 */
static const struct f71889f_board board_msi_g41m = {
	.name = "MSI G41M-P33 Combo (MS-7592)",
	.wdt_verified = 1,
	.maker = "MSI",
	.product = "G41M-P33 Combo",
	.in_mult = { 2000, 1000, 11000, 5255, 1000, 1000, 1000, 2000, 2000 },
	.in_desc = {
		"+3.3V rail (mV)",
		"CPU Vcore (mV)",
		"+12V rail (mV)",
		"+5V rail (mV)",
		"Voltage input 4 (mV, role unknown)",
		"Voltage input 5 (mV, role unknown)",
		"Voltage input 6 (mV, role unknown)",
		"3VSB rail (mV)",
		"VBAT (mV)"
	},
	.temp_desc = {
		"Temperature T1 (CPU, D1+ diode, fast response to CPU load)",
		"Temperature T2 (follows CPU load slowly)",
		"Temperature T3 (System)"
	},
	.fan_desc = {
		"CPU FAN speed (RPM)",
		"SYS FAN 2 speed (RPM)",
		"SYS FAN 1 speed (RPM)"
	},
	.fan_required = { 1, 0, 0 },
	/*
	 * ATX allows +-5 % on the main rails; the limits are +-10 % so that the
	 * 8-bit resolution (16 mV on in0, 42 mV on in3, 88 mV on in2) and the
	 * board's own tolerance never cause false alarms. Vcore (in1) changes
	 * with speed and load, the others are unknown: no default limits for
	 * them.
	 */
	.in_min = { 2970, 0, 10800, 4500, 0, 0, 0, 0, 0 },
	.in_max = { 3630, 0, 13200, 5500, 0, 0, 0, 0, 0 },
};

/* Fallback for any other board: nothing is assumed about the wiring. */
static const struct f71889f_board board_generic = {
	.name = "generic",
	.wdt_verified = 0,
	.maker = NULL,
	.product = NULL,
	.in_mult = { 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000 },
	.in_desc = {
		"Voltage input 0 (mV, raw)",
		"Voltage input 1 (mV, raw)",
		"Voltage input 2 (mV, raw)",
		"Voltage input 3 (mV, raw)",
		"Voltage input 4 (mV, raw)",
		"Voltage input 5 (mV, raw)",
		"Voltage input 6 (mV, raw)",
		"Voltage input 7 (mV, raw)",
		"Voltage input 8 (mV, raw)"
	},
	.temp_desc = {
		"Temperature sensor 1",
		"Temperature sensor 2",
		"Temperature sensor 3"
	},
	.fan_desc = {
		"Fan 1 speed (RPM)",
		"Fan 2 speed (RPM)",
		"Fan 3 speed (RPM)"
	},
	.fan_required = { 0, 0, 0 },	/* wiring unknown: nothing is assumed */
	.in_min = { 0 },
	.in_max = { 0 },
};

static const struct f71889f_board *
f71889f_find_board(void)
{
	const struct f71889f_board *board = &board_generic;
	char *maker, *product;

	maker = kern_getenv("smbios.planar.maker");
	product = kern_getenv("smbios.planar.product");
	if (maker != NULL && product != NULL &&
	    strcmp(maker, board_msi_g41m.maker) == 0 &&
	    strncmp(product, board_msi_g41m.product,
	    strlen(board_msi_g41m.product)) == 0)
		board = &board_msi_g41m;
	if (maker != NULL)
		freeenv(maker);
	if (product != NULL)
		freeenv(product);
	return (board);
}

/* 0 = off (default), 1 = on for boards where it was tested, 2 = any board */
static int f71889f_wdt_enable = 0;
static SYSCTL_NODE(_hw, OID_AUTO, f71889f, CTLFLAG_RD | CTLFLAG_MPSAFE, 0,
    "Fintek F71889F");
SYSCTL_INT(_hw_f71889f, OID_AUTO, wdt_enable, CTLFLAG_RDTUN,
    &f71889f_wdt_enable, 0,
    "Register the watchdog with watchdog(4): 1 = on, "
    "2 = on for untested boards");

struct f71889f_softc {
	device_t		dev;
	u_int			sio_port;	/* config index port */
	struct resource		*res;		/* may be NULL, see attach */
	int			rid;
	u_int			addr;		/* HWM base I/O port */
	struct mtx		mtx;		/* protects everything below */
	struct sysctl_ctx_list	sysctl_ctx;	/* our own nodes, freed first */
	const struct f71889f_board *board;
	u_int			in_mult[F71889F_NIN];
	int			reg_index;
	int			suspended;
	int			failed;		/* unreachable after resume */
	int			wdt_avail;	/* LDN 07 is enabled */
	int			wdt_armed;	/* timer is running */
	uint8_t			wdt_saved_mf2;	/* values before we armed it */
	uint8_t			wdt_saved_f0;
	eventhandler_tag	wdt_tag;	/* NULL if not registered */
	eventhandler_tag	sd_tag;		/* shutdown_final, same */
	int			wdt_shutdown;	/* going down: never re-arm */
	struct callout		poll_co;	/* temperature threshold poll */
	int			temp_warn[F71889F_NTEMP];	/* C, 0 = off */
	int			temp_crit[F71889F_NTEMP];
	int			temp_level[F71889F_NTEMP];
	int			temp_repeat[F71889F_NTEMP];
	int			temp_bad[F71889F_NTEMP];	/* reported */
	int			temp_cnt[F71889F_NTEMP];	/* polls up */
	int			grace;		/* quiet polls after resume */
	u_int			fan_min[F71889F_NFAN];	/* RPM, 0 = off */
	int			fan_required[F71889F_NFAN];
	int			fan_low[F71889F_NFAN];	/* alarm active */
	int			fan_cnt[F71889F_NFAN];	/* polls below limit */
	int			fan_repeat[F71889F_NFAN];
	int			fan_seen[F71889F_NFAN];	/* seen spinning */
	u_int			in_min[F71889F_NIN];	/* mV, 0 = off */
	u_int			in_max[F71889F_NIN];
	int			in_level[F71889F_NIN];		/* IN_LEVEL_* */
	int			in_cnt[F71889F_NIN];	/* polls off */
	int			in_repeat[F71889F_NIN];
};

/* ---- Super I/O config-mode helpers ------------------------------------ */
struct f71889f_sio {
	u_int	port;		/* config index port the chip answered on */
	u_int	base;		/* HWM base address (0 if unset) */
	int	enabled;	/* HWM logical device enabled */
};

static void
sio_enter(u_int port)
{
	outb(port, SIO_UNLOCK_KEY);
	outb(port, SIO_UNLOCK_KEY);
}

static void
sio_exit(u_int port)
{
	outb(port, SIO_LOCK_KEY);
}

static uint8_t
sio_read(u_int port, uint8_t reg)
{
	outb(port, reg);
	return (inb(port + 1));
}

static void
sio_write(u_int port, uint8_t reg, uint8_t val)
{
	outb(port, reg);
	outb(port + 1, val);
}

static uint16_t
sio_read16(u_int port, uint8_t reg)
{
	uint16_t v;

	v = (uint16_t)sio_read(port, reg) << 8;
	v |= sio_read(port, reg + 1);
	return (v);
}

/* Look for the chip and report the state of its HWM logical device. */
static int
f71889f_sio_detect(struct f71889f_sio *si)
{
	static const u_int sio_ports[] = { 0x4e, 0x2e };
	uint16_t devid, vendid;
	u_int port;
	size_t i;

	for (i = 0; i < nitems(sio_ports); i++) {
		port = sio_ports[i];

		sio_enter(port);
		devid = sio_read16(port, SIO_REG_DEVID);
		vendid = sio_read16(port, SIO_REG_VENDID);
		if (vendid == FINTEK_VENDOR_ID && devid == F71889F_CHIP_ID) {
			sio_write(port, SIO_REG_LDSEL, SIO_LDN_HWM);
			si->port = port;
			si->enabled =
			    (sio_read(port, SIO_REG_ENABLE) & 0x01) != 0;
			si->base = sio_read16(port, SIO_REG_BASE) &
			    ~(HWM_REGION_LEN - 1);
			sio_exit(port);
			return (0);
		}
		sio_exit(port);
	}
	return (ENOENT);
}

/* Put the HWM logical device back to the address the driver is using. */
static void
f71889f_sio_restore(u_int port, u_int base)
{
	sio_enter(port);
	sio_write(port, SIO_REG_LDSEL, SIO_LDN_HWM);
	sio_write(port, SIO_REG_BASE, base >> 8);
	sio_write(port, SIO_REG_BASE + 1, base & 0xff);
	sio_write(port, SIO_REG_ENABLE,
	    sio_read(port, SIO_REG_ENABLE) | 0x01);
	sio_exit(port);
}

/* ---- HWM register access ---------------------------------------------- */
static int
f71889f_read8(struct f71889f_softc *sc, uint8_t reg, uint8_t *val)
{
	int error = 0;

	mtx_lock(&sc->mtx);
	if (sc->failed)
		error = EIO;
	else if (sc->suspended)
		error = EBUSY;
	else {
		outb(sc->addr + HWM_ADDR_OFFSET, reg);
		*val = inb(sc->addr + HWM_DATA_OFFSET);
	}
	mtx_unlock(&sc->mtx);
	return (error);
}

static int
f71889f_read16(struct f71889f_softc *sc, uint8_t reg, uint16_t *val)
{
	int error = 0;
	uint16_t v;

	mtx_lock(&sc->mtx);
	if (sc->failed)
		error = EIO;
	else if (sc->suspended)
		error = EBUSY;
	else {
		outb(sc->addr + HWM_ADDR_OFFSET, reg);
		v = (uint16_t)inb(sc->addr + HWM_DATA_OFFSET) << 8;
		outb(sc->addr + HWM_ADDR_OFFSET, reg + 1);
		v |= inb(sc->addr + HWM_DATA_OFFSET);
		*val = v;
	}
	mtx_unlock(&sc->mtx);
	return (error);
}

/*
 * Check the ID registers of the hardware monitor itself. A dead or
 * unmapped port reads back as 0xff, which would otherwise look like valid
 * sensor data. Does not look at the suspended/failed flags, so it can be
 * used from attach and resume.
 */
static int
f71889f_hm_ids_ok(struct f71889f_softc *sc)
{
	static const uint8_t regs[4] = { HM_REG_CHIP_ID1, HM_REG_CHIP_ID2,
	    HM_REG_VENDOR_ID1, HM_REG_VENDOR_ID2 };
	static const uint8_t want[4] = { 0x03, 0x04, 0x19, 0x34 };
	uint8_t got[4];
	int i, ok = 1;

	mtx_lock(&sc->mtx);
	for (i = 0; i < 4; i++) {
		outb(sc->addr + HWM_ADDR_OFFSET, regs[i]);
		got[i] = inb(sc->addr + HWM_DATA_OFFSET);
		if (got[i] != want[i])
			ok = 0;
	}
	mtx_unlock(&sc->mtx);
	if (!ok)
		device_printf(sc->dev, "unexpected hardware monitor ID "
		    "%02x %02x %02x %02x (expected 03 04 19 34)\n",
		    got[0], got[1], got[2], got[3]);
	return (ok);
}

/* ---- Watchdog --------------------------------------------------------- */

/*
 * Look at the watchdog state left by the previous owner. A set timeout flag
 * means the previous boot ended with a watchdog reset; a running timer would
 * reset the machine soon and the registers survive a reset (they are powered
 * from standby), so clean up either case.
 */
static void
f71889f_wdt_check_state(struct f71889f_softc *sc, int clean)
{
	u_int port = sc->sio_port;
	uint8_t conf = 0;
	int cleaned = 0;

	mtx_lock(&sc->mtx);
	sio_enter(port);
	sio_write(port, SIO_REG_LDSEL, SIO_LDN_WDT);
	sc->wdt_avail = (sio_read(port, SIO_REG_ENABLE) & 0x01) != 0;
	if (sc->wdt_avail) {
		conf = sio_read(port, WDT_REG_CONF);
		if (clean && (conf & (WDT_CONF_STS | WDT_CONF_EN))) {
			/* counting off, flag cleared, output disabled */
			sio_write(port, WDT_REG_CONF, WDT_CONF_STS);
			sio_write(port, WDT_REG_TIME, 0);
			sio_write(port, WDT_REG_OUT,
			    sio_read(port, WDT_REG_OUT) & ~WDT_OUT_EN);
			cleaned = 1;
		}
	}
	sio_exit(port);
	mtx_unlock(&sc->mtx);

	if (cleaned && (conf & WDT_CONF_STS))
		device_printf(sc->dev, "the previous reset was caused by the "
		    "watchdog (timeout flag was set); flag cleared\n");
	if (cleaned && (conf & WDT_CONF_EN))
		device_printf(sc->dev, "watchdog was left running, stopped\n");
	/*
	 * On a board where the watchdog was not asked for nobody here owns
	 * these registers (firmware may use them), so only report.
	 */
	if (!clean && sc->wdt_avail && (conf & WDT_CONF_STS))
		device_printf(sc->dev, "watchdog timeout flag is set (left "
		    "alone, the watchdog is not enabled for this board)\n");
	if (!clean && sc->wdt_avail && (conf & WDT_CONF_EN))
		device_printf(sc->dev, "a watchdog timer is running (not "
		    "ours, left alone)\n");
}

/*
 * Stop the timer and give back what arming changed. sc->mtx held. The state
 * is read back and the writes repeated once: a timer that is left running
 * would reset the machine right after shutdown. wdt_armed stays set if the
 * timer could not be stopped, so that a later call tries again.
 */
static int
f71889f_wdt_stop_locked(struct f71889f_softc *sc)
{
	u_int port = sc->sio_port;
	uint8_t conf = WDT_CONF_EN;
	int tries;

	sio_enter(port);
	sio_write(port, SIO_REG_LDSEL, SIO_LDN_WDT);
	for (tries = 0; tries < 2 && (conf & WDT_CONF_EN) != 0; tries++) {
		/* counting off, flag cleared, everything else 0 */
		sio_write(port, WDT_REG_CONF, WDT_CONF_STS);
		sio_write(port, WDT_REG_TIME, 0);
		sio_write(port, WDT_REG_OUT, (sio_read(port, WDT_REG_OUT) &
		    ~WDT_OUT_EN) | (sc->wdt_saved_f0 & WDT_OUT_EN));
		sio_write(port, SIO_REG_MF2, (sio_read(port, SIO_REG_MF2) &
		    ~MF2_WDT_MASK) | (sc->wdt_saved_mf2 & MF2_WDT_MASK));
		conf = sio_read(port, WDT_REG_CONF);
	}
	sio_exit(port);
	if ((conf & WDT_CONF_EN) != 0) {
		device_printf(sc->dev, "cannot stop the watchdog timer "
		    "(F5 = 0x%02x)\n", conf);
		return (EIO);
	}
	sc->wdt_armed = 0;
	return (0);
}

/* Start the timer, or reload it if it is running. */
static int
f71889f_wdt_arm(struct f71889f_softc *sc, u_int count, int minutes)
{
	u_int port = sc->sio_port;
	uint8_t conf;
	int error = 0;

	mtx_lock(&sc->mtx);
	if (sc->failed || sc->suspended || sc->wdt_shutdown) {
		mtx_unlock(&sc->mtx);
		return (EBUSY);
	}
	sio_enter(port);
	sio_write(port, SIO_REG_LDSEL, SIO_LDN_WDT);
	if (!sc->wdt_armed) {
		sc->wdt_saved_f0 = sio_read(port, WDT_REG_OUT);
		sc->wdt_saved_mf2 = sio_read(port, SIO_REG_MF2);
	}
	/* ball 40 -> WDTRST#, output enable, time, then start counting */
	sio_write(port, SIO_REG_MF2,
	    sio_read(port, SIO_REG_MF2) & ~MF2_WDT_MASK);
	sio_write(port, WDT_REG_OUT, sio_read(port, WDT_REG_OUT) | WDT_OUT_EN);
	sio_write(port, WDT_REG_TIME, (uint8_t)count);
	sio_write(port, WDT_REG_CONF, WDT_CONF_EN | WDT_CONF_PULSE |
	    WDT_PSW_125MS | (minutes ? WDT_CONF_UNIT : 0));
	conf = sio_read(port, WDT_REG_CONF);
	sio_exit(port);
	if ((conf & (WDT_CONF_EN | WDT_CONF_PULSE)) !=
	    (WDT_CONF_EN | WDT_CONF_PULSE)) {
		sc->wdt_armed = 1;	/* stop restores saved */
		f71889f_wdt_stop_locked(sc);
		error = EIO;
	} else
		sc->wdt_armed = 1;
	mtx_unlock(&sc->mtx);
	return (error);
}

/* watchdog(4) callback: cmd is 0 (disarm) or log2 of the timeout in ns. */
static void
f71889f_wdog_event(void *arg, u_int cmd, int *error)
{
	struct f71889f_softc *sc = arg;
	uint64_t ns, sec;
	int minutes = 0;

	cmd &= WD_INTERVAL;
	if (cmd == 0) {
		mtx_lock(&sc->mtx);
		if (sc->wdt_armed && !sc->failed && !sc->suspended)
			f71889f_wdt_stop_locked(sc);
		mtx_unlock(&sc->mtx);
		*error = 0;
		return;
	}
	if (cmd >= 63)
		return;			/* far beyond what the chip can do */
	ns = (uint64_t)1 << cmd;
	sec = (ns + 999999999) / 1000000000;	/* round up, at least 1 s */
	if (sec > WDT_MAX_COUNT) {
		sec = (sec + 59) / 60;
		minutes = 1;
		if (sec > WDT_MAX_COUNT)
			return;		/* too long: leave *error alone */
	}
	if (f71889f_wdt_arm(sc, (u_int)sec, minutes) == 0)
		*error = 0;
}

static void f71889f_shutdown_final(void *, int);

/* ---- Temperature thresholds ------------------------------------------- */

/*
 * New alarm level for a sensor. warn/crit are degC, 0 = threshold off. On the
 * way down a level is only left when the temperature is THR_HYST_C below it.
 */
static int
f71889f_thr_level(int cur, int temp, int warn, int crit)
{
	if (crit != THR_OFF && (temp >= crit ||
	    (cur == TEMP_LEVEL_CRIT && temp > crit - THR_HYST_C)))
		return (TEMP_LEVEL_CRIT);
	if (warn != THR_OFF && (temp >= warn ||
	    (cur >= TEMP_LEVEL_WARN && temp > warn - THR_HYST_C)))
		return (TEMP_LEVEL_WARN);
	return (TEMP_LEVEL_OK);
}

static void
f71889f_thr_notify(struct f71889f_softc *sc, int i, int level, int temp)
{
	static const char *const type[] = { "TEMP_OK", "TEMP_WARN",
	    "TEMP_CRIT" };
	char data[96];

	snprintf(data, sizeof(data), "unit=%d sensor=temp%d temp=%d warn=%d "
	    "crit=%d", device_get_unit(sc->dev), i, temp, sc->temp_warn[i],
	    sc->temp_crit[i]);
	if (level == TEMP_LEVEL_OK)
		device_printf(sc->dev, "temp%d back to normal: %d C\n", i,
		    temp);
	else
		device_printf(sc->dev,
		    "temp%d %s: %d C (warn %d, crit %d)\n", i,
		    level == TEMP_LEVEL_CRIT ? "CRITICAL" : "warning", temp,
		    sc->temp_warn[i], sc->temp_crit[i]);
	devctl_notify("HW", "f71889f", type[level], data);
}

/* Read the temperatures and judge them. sc->mtx held. */
static void
f71889f_poll_temps(struct f71889f_softc *sc)
{
	int i, temp, level;

	for (i = 0; i < F71889F_NTEMP; i++) {
		outb(sc->addr + HWM_ADDR_OFFSET, REG_TEMP(i));
		temp = (int8_t)inb(sc->addr + HWM_DATA_OFFSET);
		if (temp < TEMP_MIN_C || temp > TEMP_MAX_C) {
			/* open or broken sensor: say so once, no verdict */
			sc->temp_cnt[i] = 0;
			if ((sc->temp_warn[i] != THR_OFF ||
			    sc->temp_crit[i] != THR_OFF) && !sc->temp_bad[i]) {
				char data[48];

				sc->temp_bad[i] = 1;
				snprintf(data, sizeof(data),
				    "unit=%d sensor=temp%d",
				    device_get_unit(sc->dev), i);
				device_printf(sc->dev, "temp%d reading is "
				    "invalid, thresholds not enforced\n", i);
				devctl_notify("HW", "f71889f", "TEMP_FAIL",
				    data);
			}
			continue;
		}
		sc->temp_bad[i] = 0;
		level = f71889f_thr_level(sc->temp_level[i], temp,
		    sc->temp_warn[i], sc->temp_crit[i]);
		/*
		 * Going up needs TEMP_DEBOUNCE polls in a row, so that one bad
		 * sample cannot raise TEMP_CRIT (and power the machine off).
		 * Going down is immediate, the hysteresis already holds it.
		 */
		if (level > sc->temp_level[i] &&
		    ++sc->temp_cnt[i] < TEMP_DEBOUNCE)
			continue;
		sc->temp_cnt[i] = 0;
		if (level != sc->temp_level[i]) {
			sc->temp_level[i] = level;
			sc->temp_repeat[i] = 0;
			f71889f_thr_notify(sc, i, level, temp);
		} else if (level == TEMP_LEVEL_CRIT &&
		    ++sc->temp_repeat[i] >= THR_CRIT_REPEAT) {
			sc->temp_repeat[i] = 0;
			f71889f_thr_notify(sc, i, level, temp);
		}
	}
}

/*
 * Is a fan too slow? min is the limit in RPM, 0 = not watched. Once the
 * alarm is on it only ends when the fan is clearly above the limit again.
 */
static int
f71889f_fan_is_low(int alarm, u_int rpm, u_int min)
{
	if (min == 0)
		return (0);
	if (alarm)
		return (rpm < min + min / 10 + FAN_HYST_RPM);
	return (rpm < min);
}

static void
f71889f_fan_notify(struct f71889f_softc *sc, int i, int low, u_int rpm,
    u_int min)
{
	char data[96];

	snprintf(data, sizeof(data), "unit=%d sensor=fan%d rpm=%u min=%u "
	    "required=%d", device_get_unit(sc->dev), i, rpm, min,
	    sc->fan_required[i]);
	if (low)
		device_printf(sc->dev, "fan%d LOW: %u RPM (limit %u%s)\n", i,
		    rpm, min, sc->fan_required[i] ? ", required fan" : "");
	else
		device_printf(sc->dev, "fan%d back to normal: %u RPM\n", i,
		    rpm);
	devctl_notify("HW", "f71889f", low ? "FAN_LOW" : "FAN_OK", data);
}

/* Read the fans and judge them. sc->mtx held. */
static void
f71889f_poll_fans(struct f71889f_softc *sc)
{
	u_int raw, rpm, min;
	int i, low;

	for (i = 0; i < F71889F_NFAN; i++) {
		outb(sc->addr + HWM_ADDR_OFFSET, REG_FAN(i));
		raw = (u_int)inb(sc->addr + HWM_DATA_OFFSET) << 8;
		outb(sc->addr + HWM_ADDR_OFFSET, REG_FAN(i) + 1);
		raw |= inb(sc->addr + HWM_DATA_OFFSET);
		rpm = (raw == 0 || raw >= 0x0fff) ? 0 : FAN_CLOCK / raw;
		if (rpm > 0)
			sc->fan_seen[i] = 1;

		min = sc->fan_min[i];
		if (sc->fan_required[i]) {
			if (min < 1)
				min = 1;	/* at least: it must turn */
		} else if (!sc->fan_seen[i])
			min = 0;		/* maybe absent: wait */

		low = f71889f_fan_is_low(sc->fan_low[i], rpm, min);
		if (low != sc->fan_low[i]) {
			if (low && ++sc->fan_cnt[i] < FAN_DEBOUNCE)
				continue;	/* not yet, could be a glitch */
			sc->fan_cnt[i] = 0;
			sc->fan_low[i] = low;
			sc->fan_repeat[i] = 0;
			f71889f_fan_notify(sc, i, low, rpm, min);
		} else {
			sc->fan_cnt[i] = 0;
			if (low && ++sc->fan_repeat[i] >= THR_CRIT_REPEAT) {
				sc->fan_repeat[i] = 0;
				f71889f_fan_notify(sc, i, low, rpm, min);
			}
		}
	}
}

/* Scaled voltage in mV. */
static u_int
f71889f_in_mv(uint8_t raw, u_int mult)
{
	uint64_t mv = ((uint64_t)raw * IN_LSB_MV * mult) / 1000;

	return (mv > 0x7fffffff ? 0x7fffffff : (u_int)mv);
}

/*
 * Level for a voltage. A level is left only when the voltage is back inside
 * the limits by the hysteresis: 1 % of the limit or one ADC step, whichever
 * is larger, so that quantisation noise does not make the alarm flap.
 */
static int
f71889f_in_level(int cur, u_int mv, u_int min, u_int max, u_int mult)
{
	u_int step = IN_LSB_MV * mult / 1000, h;

	if (step < 1)
		step = 1;
	if (min != 0) {
		h = min / 100 > step ? min / 100 : step;
		if (mv < min || (cur == IN_LEVEL_LOW && mv < min + h))
			return (IN_LEVEL_LOW);
	}
	if (max != 0) {
		h = max / 100 > step ? max / 100 : step;
		if (mv > max || (cur == IN_LEVEL_HIGH && mv + h > max))
			return (IN_LEVEL_HIGH);
	}
	return (IN_LEVEL_OK);
}

static void
f71889f_in_notify(struct f71889f_softc *sc, int i, int level, u_int mv)
{
	char data[96];

	snprintf(data, sizeof(data), "unit=%d sensor=in%d mv=%u min=%u max=%u",
	    device_get_unit(sc->dev), i, mv, sc->in_min[i], sc->in_max[i]);
	if (level == IN_LEVEL_OK)
		device_printf(sc->dev, "in%d back to normal: %u mV\n", i, mv);
	else
		device_printf(sc->dev, "in%d %s: %u mV (limits %u..%u)\n", i,
		    level == IN_LEVEL_LOW ? "LOW" : "HIGH", mv, sc->in_min[i],
		    sc->in_max[i]);
	devctl_notify("HW", "f71889f", level == IN_LEVEL_LOW ? "VOLT_LOW" :
	    level == IN_LEVEL_HIGH ? "VOLT_HIGH" : "VOLT_OK", data);
}

/* Read the voltages and judge them. sc->mtx held. */
static void
f71889f_poll_ins(struct f71889f_softc *sc)
{
	u_int mv;
	int i, level;

	for (i = 0; i < F71889F_NIN; i++) {
		if (sc->in_min[i] == 0 && sc->in_max[i] == 0 &&
		    sc->in_level[i] == IN_LEVEL_OK)
			continue;
		outb(sc->addr + HWM_ADDR_OFFSET, REG_IN(i));
		mv = f71889f_in_mv(inb(sc->addr + HWM_DATA_OFFSET),
		    sc->in_mult[i]);
		level = f71889f_in_level(sc->in_level[i], mv, sc->in_min[i],
		    sc->in_max[i], sc->in_mult[i]);
		if (level != sc->in_level[i]) {
			if (level != IN_LEVEL_OK &&
			    ++sc->in_cnt[i] < IN_DEBOUNCE)
				continue;	/* not yet, could be a glitch */
			sc->in_cnt[i] = 0;
			sc->in_level[i] = level;
			sc->in_repeat[i] = 0;
			f71889f_in_notify(sc, i, level, mv);
		} else {
			sc->in_cnt[i] = 0;
			if (level != IN_LEVEL_OK &&
			    ++sc->in_repeat[i] >= THR_CRIT_REPEAT) {
				sc->in_repeat[i] = 0;
				f71889f_in_notify(sc, i, level, mv);
			}
		}
	}
}

/* Runs with sc->mtx held (callout_init_mtx). */
static void
f71889f_poll(void *arg)
{
	struct f71889f_softc *sc = arg;

	if (!sc->failed && !sc->suspended) {
		if (sc->grace > 0)
			sc->grace--;	/* just resumed: settling */
		else {
			f71889f_poll_temps(sc);
			f71889f_poll_fans(sc);
			f71889f_poll_ins(sc);
		}
	}
	callout_reset(&sc->poll_co, THR_POLL_SECS * hz, f71889f_poll, sc);
}

/* ---- sysctl handlers -------------------------------------------------- */
static int
f71889f_sysctl_temp(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	uint8_t raw;
	int val, error;

	error = f71889f_read8(sc, REG_TEMP(arg2), &raw);
	if (error != 0)
		return (error);
	val = (int8_t)raw;
	if (val < TEMP_MIN_C || val > TEMP_MAX_C)
		return (EIO);		/* open or broken sensor */
	val = val * 10 + TEMP_ZEROC_DK;
	return (sysctl_handle_int(oidp, &val, 0, req));
}

static int
f71889f_sysctl_in(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	uint8_t raw;
	u_int mult;
	int val, error;

	error = f71889f_read8(sc, REG_IN(arg2), &raw);
	if (error != 0)
		return (error);
	mtx_lock(&sc->mtx);
	mult = sc->in_mult[arg2];
	mtx_unlock(&sc->mtx);
	val = (int)f71889f_in_mv(raw, mult);
	return (sysctl_handle_int(oidp, &val, 0, req));
}

static int
f71889f_sysctl_mult(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	u_int val;
	int error;

	mtx_lock(&sc->mtx);
	val = sc->in_mult[arg2];
	mtx_unlock(&sc->mtx);
	error = sysctl_handle_int(oidp, &val, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	if (val < IN_MULT_MIN || val > IN_MULT_MAX)
		return (EINVAL);
	mtx_lock(&sc->mtx);
	sc->in_mult[arg2] = val;
	mtx_unlock(&sc->mtx);
	return (0);
}

static int
f71889f_sysctl_fan(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	uint16_t raw;
	int val, error;

	error = f71889f_read16(sc, REG_FAN(arg2), &raw);
	if (error != 0)
		return (error);
	val = (raw == 0 || raw >= 0x0fff) ? 0 : FAN_CLOCK / raw;
	return (sysctl_handle_int(oidp, &val, 0, req));
}

/* arg2 = sensor * 2 + (0 for warn, 1 for crit); value in deci-Kelvin. */
static int
f71889f_sysctl_thr(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	int idx = (int)(arg2 >> 1), crit = (int)(arg2 & 1);
	int *thr = crit ? sc->temp_crit : sc->temp_warn;
	int *other = crit ? sc->temp_warn : sc->temp_crit;
	int val, c, error;

	mtx_lock(&sc->mtx);
	c = thr[idx];
	mtx_unlock(&sc->mtx);
	val = (c == THR_OFF) ? 0 : c * 10 + TEMP_ZEROC_DK;
	error = sysctl_handle_int(oidp, &val, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	/*
	 * sysctl(8) insists on a unit for "IK" values, so "0" cannot be typed;
	 * anything at or below 0 C is not a usable threshold and means "off"
	 * ("0C", "0K" and "-273.1C" all work).
	 */
	/* Rounds to 0 C or less; sysctl(8) turns "0C" into 2732. */
	if (val < TEMP_ZEROC_DK + 5)
		c = THR_OFF;
	else {
		c = (val - TEMP_ZEROC_DK + 5) / 10;
		if (c > TEMP_MAX_C)
			return (EINVAL);
	}
	mtx_lock(&sc->mtx);
	if (c != THR_OFF && other[idx] != THR_OFF &&
	    (crit ? c <= other[idx] : c >= other[idx])) {
		mtx_unlock(&sc->mtx);
		return (EINVAL);		/* warn must stay below crit */
	}
	thr[idx] = c;
	/*
	 * The alarm level is kept: the next poll compares it with the new
	 * thresholds and sends the matching event (TEMP_OK if the threshold was
	 * switched off while the alarm was active), so devd never misses it.
	 */
	sc->temp_repeat[idx] = 0;
	sc->temp_cnt[idx] = 0;
	mtx_unlock(&sc->mtx);
	return (0);
}

/* arg2 = input * 2 + (0 for min, 1 for max); value in mV, 0 = off */
static int
f71889f_sysctl_inlim(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	int idx = (int)(arg2 >> 1), max = (int)(arg2 & 1);
	u_int *lim = max ? sc->in_max : sc->in_min;
	u_int *other = max ? sc->in_min : sc->in_max;
	int val, error;

	mtx_lock(&sc->mtx);
	val = (int)lim[idx];
	mtx_unlock(&sc->mtx);
	error = sysctl_handle_int(oidp, &val, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	if (val < 0 || val > IN_LIMIT_MAX)
		return (EINVAL);
	mtx_lock(&sc->mtx);
	if (val != 0 && other[idx] != 0 &&
	    (max ? (u_int)val <= other[idx] : (u_int)val >= other[idx])) {
		mtx_unlock(&sc->mtx);
		return (EINVAL);		/* min must stay below max */
	}
	lim[idx] = (u_int)val;
	/* the level is kept: the next poll ends or confirms the alarm */
	sc->in_cnt[idx] = 0;
	sc->in_repeat[idx] = 0;
	mtx_unlock(&sc->mtx);
	return (0);
}

/* arg2 = fan * 2 + (0 for min RPM, 1 for required flag) */
static int
f71889f_sysctl_fancfg(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	int idx = (int)(arg2 >> 1), req_flag = (int)(arg2 & 1);
	int val, error;

	mtx_lock(&sc->mtx);
	val = req_flag ? sc->fan_required[idx] : (int)sc->fan_min[idx];
	mtx_unlock(&sc->mtx);
	error = sysctl_handle_int(oidp, &val, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	if (req_flag ? (val != 0 && val != 1) : (val < 0 || val > FAN_MIN_MAX))
		return (EINVAL);
	mtx_lock(&sc->mtx);
	if (req_flag)
		sc->fan_required[idx] = val;
	else
		sc->fan_min[idx] = (u_int)val;
	/* the alarm state is kept: the next poll ends or confirms it */
	sc->fan_cnt[idx] = 0;
	sc->fan_repeat[idx] = 0;
	mtx_unlock(&sc->mtx);
	return (0);
}

static int
f71889f_sysctl_regidx(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	int val, error;

	mtx_lock(&sc->mtx);
	val = sc->reg_index;
	mtx_unlock(&sc->mtx);
	error = sysctl_handle_int(oidp, &val, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	if (val < 0 || val > 0xff)
		return (EINVAL);
	mtx_lock(&sc->mtx);
	sc->reg_index = val;
	mtx_unlock(&sc->mtx);
	return (0);
}

static int
f71889f_sysctl_regval(SYSCTL_HANDLER_ARGS)
{
	struct f71889f_softc *sc = arg1;
	uint8_t raw;
	int idx, val, error;

	mtx_lock(&sc->mtx);
	idx = sc->reg_index;
	mtx_unlock(&sc->mtx);
	error = f71889f_read8(sc, (uint8_t)idx, &raw);
	if (error != 0)
		return (error);
	val = raw;
	return (sysctl_handle_int(oidp, &val, 0, req));
}

/* ---- newbus ----------------------------------------------------------- */
static void
f71889f_identify(driver_t *driver, device_t parent)
{
	struct f71889f_sio si;
	device_t child;

	if (device_find_child(parent, "f71889f", -1) != NULL)
		return;
	if (f71889f_sio_detect(&si) != 0)
		return;
	if (!si.enabled) {
		printf("f71889f: hardware monitor LDN is disabled\n");
		return;
	}
	if (si.base < 0x100 || si.base >= 0xfff8) {
		printf("f71889f: invalid HWM base address 0x%x\n", si.base);
		return;
	}

	child = BUS_ADD_CHILD(parent, ISA_ORDER_SPECULATIVE, "f71889f", -1);
	if (child == NULL) {
		printf("f71889f: cannot add child\n");
		return;
	}
	bus_set_resource(child, SYS_RES_IOPORT, 0, si.base, HWM_REGION_LEN);
}

static int
f71889f_probe(device_t dev)
{
	rman_res_t start, count;

	if (isa_get_logicalid(dev) != 0)	/* PnP device, not ours */
		return (ENXIO);
	if (bus_get_resource(dev, SYS_RES_IOPORT, 0, &start, &count) != 0)
		return (ENXIO);

	device_set_desc(dev, "Fintek F71889F hardware monitor");
	return (BUS_PROBE_DEFAULT);
}

static int
f71889f_attach(device_t dev)
{
	struct f71889f_softc *sc = device_get_softc(dev);
	struct sysctl_ctx_list *ctx;
	struct sysctl_oid_list *kids;
	const struct f71889f_board *board;
	struct f71889f_sio si;
	rman_res_t start, count;
	char name[40], desc[64];
	int i;

	sc->dev = dev;
	mtx_init(&sc->mtx, "f71889f", NULL, MTX_DEF);

	if (bus_get_resource(dev, SYS_RES_IOPORT, 0, &start, &count) != 0) {
		mtx_destroy(&sc->mtx);
		return (ENXIO);
	}
	sc->addr = (u_int)start;

	/*
	 * The child device created by identify() outlives a module unload, so
	 * identify() may have run long ago. Make sure the chip is still there
	 * and still decodes the address we were given; a dead or reset chip
	 * would otherwise read back as 0xff everywhere.
	 */
	if (f71889f_sio_detect(&si) != 0 || !si.enabled ||
	    si.base != sc->addr) {
		device_printf(dev, "chip not found or hardware monitor reset "
		    "(expected base 0x%x)\n", sc->addr);
		mtx_destroy(&sc->mtx);
		return (ENXIO);
	}
	if (!f71889f_hm_ids_ok(sc)) {
		mtx_destroy(&sc->mtx);
		return (ENXIO);
	}
	sc->sio_port = si.port;
	sc->wdt_tag = NULL;
	sc->sd_tag = NULL;
	sc->wdt_armed = 0;
	sc->wdt_shutdown = 0;

	/*
	 * ACPI frequently reserves the Super I/O ranges as system resources,
	 * in which case the allocation fails. The registers are still
	 * accessible, so just carry on with raw port access.
	 */
	sc->rid = 0;
	sc->res = bus_alloc_resource_any(dev, SYS_RES_IOPORT, &sc->rid,
	    RF_ACTIVE);
	if (sc->res == NULL)
		device_printf(dev, "I/O range 0x%x-0x%x is reserved by "
		    "another driver (ACPI?), using raw port access\n",
		    sc->addr, sc->addr + HWM_REGION_LEN - 1);

	board = f71889f_find_board();
	sc->board = board;
	if (board == &board_generic)
		device_printf(dev, "unknown board, voltage inputs are raw "
		    "(8 mV per step); calibrate with dev.f71889f.%d.inN_mult\n",
		    device_get_unit(dev));
	else
		device_printf(dev, "board profile: %s\n", board->name);

	for (i = 0; i < F71889F_NIN; i++)
		sc->in_mult[i] = board->in_mult[i];
	for (i = 0; i < F71889F_NTEMP; i++) {
		int v;

		sc->temp_warn[i] = sc->temp_crit[i] = THR_OFF;
		sc->temp_level[i] = TEMP_LEVEL_OK;
		sc->temp_repeat[i] = 0;
		sc->temp_bad[i] = 0;
		sc->temp_cnt[i] = 0;
		snprintf(name, sizeof(name), "hw.f71889f.temp%d_warn", i);
		v = 0;
		TUNABLE_INT_FETCH(name, &v);
		if (v >= 1 && v <= TEMP_MAX_C)
			sc->temp_warn[i] = v;
		else if (v != 0)
			device_printf(dev,
			    "%s=%d is out of range 1..%d, ignored\n",
			    name, v, TEMP_MAX_C);
		snprintf(name, sizeof(name), "hw.f71889f.temp%d_crit", i);
		v = 0;
		TUNABLE_INT_FETCH(name, &v);
		if (v >= 1 && v <= TEMP_MAX_C)
			sc->temp_crit[i] = v;
		else if (v != 0)
			device_printf(dev,
			    "%s=%d is out of range 1..%d, ignored\n",
			    name, v, TEMP_MAX_C);
		if (sc->temp_warn[i] != THR_OFF &&
		    sc->temp_crit[i] != THR_OFF &&
		    sc->temp_warn[i] >= sc->temp_crit[i]) {
			device_printf(dev,
			    "temp%d: warn %d must be below crit %d, "
			    "thresholds ignored\n", i, sc->temp_warn[i],
			    sc->temp_crit[i]);
			sc->temp_warn[i] = sc->temp_crit[i] = THR_OFF;
		}
	}
	for (i = 0; i < F71889F_NIN; i++) {
		int v;

		sc->in_min[i] = board->in_min[i];
		sc->in_max[i] = board->in_max[i];
		sc->in_level[i] = IN_LEVEL_OK;
		sc->in_cnt[i] = sc->in_repeat[i] = 0;
		snprintf(name, sizeof(name), "hw.f71889f.in%d_min", i);
		v = TUN_UNSET;
		TUNABLE_INT_FETCH(name, &v);
		if (v >= 0 && v <= IN_LIMIT_MAX)
			sc->in_min[i] = (u_int)v;
		else if (v != TUN_UNSET)
			device_printf(dev,
			    "%s=%d is out of range 0..%d, ignored\n",
			    name, v, IN_LIMIT_MAX);
		snprintf(name, sizeof(name), "hw.f71889f.in%d_max", i);
		v = TUN_UNSET;
		TUNABLE_INT_FETCH(name, &v);
		if (v >= 0 && v <= IN_LIMIT_MAX)
			sc->in_max[i] = (u_int)v;
		else if (v != TUN_UNSET)
			device_printf(dev,
			    "%s=%d is out of range 0..%d, ignored\n",
			    name, v, IN_LIMIT_MAX);
		if (sc->in_min[i] != 0 && sc->in_max[i] != 0 &&
		    sc->in_min[i] >= sc->in_max[i]) {
			device_printf(dev,
			    "in%d: min %u must be below max %u, "
			    "limits ignored\n",
			    i, sc->in_min[i], sc->in_max[i]);
			sc->in_min[i] = sc->in_max[i] = 0;
		}
	}
	for (i = 0; i < F71889F_NFAN; i++) {
		int v;

		sc->fan_min[i] = 0;
		sc->fan_required[i] = board->fan_required[i];
		sc->fan_low[i] = sc->fan_cnt[i] = sc->fan_repeat[i] = 0;
		sc->fan_seen[i] = 0;
		snprintf(name, sizeof(name), "hw.f71889f.fan%d_min", i);
		v = 0;
		TUNABLE_INT_FETCH(name, &v);
		if (v >= 0 && v <= FAN_MIN_MAX)
			sc->fan_min[i] = (u_int)v;
		else
			device_printf(dev,
			    "%s=%d is out of range 0..%d, ignored\n",
			    name, v, FAN_MIN_MAX);
		snprintf(name, sizeof(name), "hw.f71889f.fan%d_required", i);
		v = sc->fan_required[i];
		TUNABLE_INT_FETCH(name, &v);
		sc->fan_required[i] = (v != 0);
	}
	sc->reg_index = 0;
	sc->suspended = 0;
	sc->failed = 0;
	sc->grace = 0;

	f71889f_wdt_check_state(sc, board->wdt_verified ||
	    f71889f_wdt_enable != 0);
	if (f71889f_wdt_enable != 0) {
		if (!sc->wdt_avail)
			device_printf(dev, "watchdog requested but its logical "
			    "device (LDN 7) is disabled\n");
		else if (f71889f_wdt_enable < 2 && !board->wdt_verified)
			device_printf(dev, "watchdog not tested on this board; "
			    "set hw.f71889f.wdt_enable=2 to use it anyway\n");
		else {
			sc->wdt_tag = EVENTHANDLER_REGISTER(watchdog_list,
			    f71889f_wdog_event, sc, 0);
			sc->sd_tag = EVENTHANDLER_REGISTER(shutdown_final,
			    f71889f_shutdown_final, sc, SHUTDOWN_PRI_LAST);
			device_printf(dev, "watchdog registered (125 ms pulse "
			    "on WDTRST#)\n");
		}
	}

	/*
	 * Our nodes live in a private context so that detach can remove them
	 * before the mutex is destroyed.
	 */
	sysctl_ctx_init(&sc->sysctl_ctx);
	ctx = &sc->sysctl_ctx;
	kids = SYSCTL_CHILDREN(device_get_sysctl_tree(dev));

	for (i = 0; i < F71889F_NTEMP; i++) {
		snprintf(name, sizeof(name), "temp%d", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RD | CTLFLAG_MPSAFE, sc, i,
		    f71889f_sysctl_temp, "IK", board->temp_desc[i]);
	}
	for (i = 0; i < F71889F_NTEMP; i++) {
		snprintf(name, sizeof(name), "temp%d_warn", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, i * 2,
		    f71889f_sysctl_thr, "IK",
		    "Warning threshold (0C = off, e.g. 60C)");
		snprintf(name, sizeof(name), "temp%d_crit", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, i * 2 + 1,
		    f71889f_sysctl_thr, "IK",
		    "Critical threshold (0C = off, e.g. 70C)");
	}
	for (i = 0; i < F71889F_NIN; i++) {
		snprintf(name, sizeof(name), "in%d", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RD | CTLFLAG_MPSAFE, sc, i,
		    f71889f_sysctl_in, "I", board->in_desc[i]);

		snprintf(name, sizeof(name), "in%d_mult", i);
		snprintf(desc, sizeof(desc),
		    "Scale factor for in%d, 1000 = x1.000 (%d..%d)", i,
		    IN_MULT_MIN, IN_MULT_MAX);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_UINT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, i,
		    f71889f_sysctl_mult, "IU", desc);
		snprintf(name, sizeof(name), "in%d_min", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, i * 2,
		    f71889f_sysctl_inlim, "I",
		    "Alarm below this voltage in mV (0 = off)");
		snprintf(name, sizeof(name), "in%d_max", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, i * 2 + 1,
		    f71889f_sysctl_inlim, "I",
		    "Alarm above this voltage in mV (0 = off)");
	}
	for (i = 0; i < F71889F_NFAN; i++) {
		snprintf(name, sizeof(name), "fan%d", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RD | CTLFLAG_MPSAFE, sc, i,
		    f71889f_sysctl_fan, "I", board->fan_desc[i]);
		snprintf(name, sizeof(name), "fan%d_min", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, i * 2,
		    f71889f_sysctl_fancfg, "I",
		    "Alarm below this speed in RPM (0 = off)");
		snprintf(name, sizeof(name), "fan%d_required", i);
		SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, name,
		    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, i * 2 + 1,
		    f71889f_sysctl_fancfg, "I",
		    "1 = this fan must always run (a stopped fan alarms)");
	}
	SYSCTL_ADD_INT(ctx, kids, OID_AUTO, "wdt_active", CTLFLAG_RD,
	    &sc->wdt_armed, 0, "Watchdog timer is running");
	callout_init_mtx(&sc->poll_co, &sc->mtx, 0);
	mtx_lock(&sc->mtx);
	callout_reset(&sc->poll_co, THR_POLL_SECS * hz, f71889f_poll, sc);
	mtx_unlock(&sc->mtx);
	SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, "reg_index",
	    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, sc, 0,
	    f71889f_sysctl_regidx, "I", "HWM register index for raw access");
	SYSCTL_ADD_PROC(ctx, kids, OID_AUTO, "reg_value",
	    CTLTYPE_INT | CTLFLAG_RD | CTLFLAG_MPSAFE, sc, 0,
	    f71889f_sysctl_regval, "I", "Value of HWM register reg_index");

	return (0);
}

static int
f71889f_detach(device_t dev)
{
	struct f71889f_softc *sc = device_get_softc(dev);
	int error;

	/* No handler may run once the mutex is gone: drop the nodes first. */
	error = sysctl_ctx_free(&sc->sysctl_ctx);
	if (error != 0)
		return (error);
	callout_drain(&sc->poll_co);	/* the handler takes sc->mtx */
	if (sc->sd_tag != NULL) {
		EVENTHANDLER_DEREGISTER(shutdown_final, sc->sd_tag);
		sc->sd_tag = NULL;
	}
	if (sc->wdt_tag != NULL) {
		/* waits for a running callback to finish */
		EVENTHANDLER_DEREGISTER(watchdog_list, sc->wdt_tag);
		sc->wdt_tag = NULL;
	}
	mtx_lock(&sc->mtx);
	if (sc->wdt_armed) {
		device_printf(dev, "watchdog was running, stopped by detach\n");
		if (!sc->failed && !sc->suspended)
			f71889f_wdt_stop_locked(sc);
	}
	mtx_unlock(&sc->mtx);
	if (sc->res != NULL)
		bus_release_resource(dev, SYS_RES_IOPORT, sc->rid, sc->res);
	mtx_destroy(&sc->mtx);
	return (0);
}

static int
f71889f_suspend(device_t dev)
{
	struct f71889f_softc *sc = device_get_softc(dev);

	if (bootverbose)
		device_printf(dev, "suspend\n");
	mtx_lock(&sc->mtx);
	if (sc->wdt_armed) {
		/* watchdogd arms it again with its next ping after resume */
		f71889f_wdt_stop_locked(sc);
		if (bootverbose)
			device_printf(dev, "watchdog stopped for suspend\n");
	}
	sc->suspended = 1;
	mtx_unlock(&sc->mtx);
	return (0);
}

/*
 * Runs after the file systems are synced, just before the machine resets or
 * powers off. A timer left running would survive the reset (the registers
 * are powered from standby) and hit the machine again during firmware POST.
 */
static void
f71889f_wdt_shutdown(struct f71889f_softc *sc)
{
	mtx_lock(&sc->mtx);
	sc->wdt_shutdown = 1;		/* a late ping must not arm it again */
	if (sc->wdt_armed && !sc->failed && !sc->suspended)
		f71889f_wdt_stop_locked(sc);
	mtx_unlock(&sc->mtx);
}

static int
f71889f_shutdown(device_t dev)
{
	f71889f_wdt_shutdown(device_get_softc(dev));
	return (0);
}

/*
 * The newbus shutdown method is skipped by "reboot -n" / "halt -n" (no
 * sync), shutdown_final runs on every way down, panics included.
 */
static void
f71889f_shutdown_final(void *arg, int howto)
{
	(void)howto;
	f71889f_wdt_shutdown(arg);
}

static int
f71889f_resume(device_t dev)
{
	struct f71889f_softc *sc = device_get_softc(dev);
	struct f71889f_sio si;
	int ok = 0, tries, i;

	/*
	 * The firmware normally reprograms the Super I/O on resume. Check that
	 * the HWM logical device is back where it was and put it back if not.
	 * The chip may not answer straight away, so retry a few times before
	 * giving up for good.
	 */
	for (tries = 0; tries < RESUME_TRIES && !ok; tries++) {
		if (tries > 0)
			DELAY(RESUME_RETRY_US);
		if (f71889f_sio_detect(&si) != 0)
			continue;
		if (!si.enabled || si.base != sc->addr) {
			device_printf(dev, "hardware monitor was reset by the "
			    "firmware (enabled=%d, base=0x%x), restoring\n",
			    si.enabled, si.base);
			f71889f_sio_restore(si.port, sc->addr);
			if (f71889f_sio_detect(&si) != 0 || !si.enabled ||
			    si.base != sc->addr)
				continue;
		}
		/* The LDN is mapped again; make sure the monitor answers. */
		if (f71889f_hm_ids_ok(sc))
			ok = 1;
	}
	if (!ok)
		device_printf(dev,
		    "hardware monitor not reachable after resume\n");
	else if (bootverbose)
		device_printf(dev, "resume: hardware monitor ok\n");
	if (ok && sc->wdt_tag != NULL) {
		/* the firmware may have left the watchdog LDN disabled */
		mtx_lock(&sc->mtx);
		sio_enter(sc->sio_port);
		sio_write(sc->sio_port, SIO_REG_LDSEL, SIO_LDN_WDT);
		sc->wdt_avail =
		    (sio_read(sc->sio_port, SIO_REG_ENABLE) & 0x01) != 0;
		sio_exit(sc->sio_port);
		mtx_unlock(&sc->mtx);
		if (!sc->wdt_avail)
			device_printf(dev,
			    "the watchdog logical device (LDN 7) is disabled "
			    "after resume, the watchdog will not work\n");
	}

	mtx_lock(&sc->mtx);
	sc->failed = !ok;
	sc->suspended = 0;
	/*
	 * Start from a clean state: counters that were half way before the
	 * sleep must not add up with the first noisy readings after it, and
	 * the sensors get a few polls to settle (a fan may be spinning up).
	 */
	for (i = 0; i < F71889F_NTEMP; i++)
		sc->temp_cnt[i] = sc->temp_repeat[i] = 0;
	for (i = 0; i < F71889F_NFAN; i++)
		sc->fan_cnt[i] = sc->fan_repeat[i] = 0;
	for (i = 0; i < F71889F_NIN; i++)
		sc->in_cnt[i] = sc->in_repeat[i] = 0;
	sc->grace = RESUME_GRACE_POLLS;
	mtx_unlock(&sc->mtx);
	if (!ok) {
		char data[24];

		/* nothing is monitored any more: tell devd */
		snprintf(data, sizeof(data), "unit=%d", device_get_unit(dev));
		devctl_notify("HW", "f71889f", "MONITOR_FAIL", data);
	}
	return (0);
}

static device_method_t f71889f_methods[] = {
	DEVMETHOD(device_identify,	f71889f_identify),
	DEVMETHOD(device_probe,		f71889f_probe),
	DEVMETHOD(device_attach,	f71889f_attach),
	DEVMETHOD(device_detach,	f71889f_detach),
	DEVMETHOD(device_shutdown,	f71889f_shutdown),
	DEVMETHOD(device_suspend,	f71889f_suspend),
	DEVMETHOD(device_resume,	f71889f_resume),
	DEVMETHOD_END
};

static driver_t f71889f_driver = {
	"f71889f",
	f71889f_methods,
	sizeof(struct f71889f_softc)
};

DRIVER_MODULE(f71889f, isa, f71889f_driver, 0, 0);
MODULE_VERSION(f71889f, 8);

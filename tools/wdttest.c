/*-
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Program:   f71889f
 * File:      tools/wdttest.c
 * Created:   2026-12-05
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
 * wdttest - arm the F71889F watchdog once and see whether it resets the
 * machine.
 *
 * The chip has a watchdog timer (LDN 0x07), but its reset output only helps
 * if the board wires it to something. Two outputs exist:
 *
 *   pin    ball 40 switched from GPIO12 to WDTRST# (reg 0x2b[5:4] = 00) and
 *          WDOUT_EN set (LDN 07 reg 0xf0 bit 7). This is what the Linux
 *          f71808e_wdt driver uses.
 *   pwrok  WDT_RST_EN (LDN 0a reg 0xf6 bit 5): the watchdog drops PWROK.
 *
 * The program arms the timer for a few seconds, does NOT keep it alive and
 * watches the chip's own timeout flag (LDN 07 reg 0xf5 bit 6):
 *   - the machine resets            -> that output reaches the reset logic
 *   - flag set, no reset            -> the chip timed out, output not wired
 *   - no flag                       -> the timer did not run
 * Afterwards every register it touched is put back. Ctrl-C, SIGTERM and
 * SIGHUP also disarm and restore. (kill -9 leaves the timer armed, and the
 * machine will reset when it expires.)
 *
 * Needs root and /dev/io (securelevel -1).
 *
 * Build: cc -O2 -o wdttest wdttest.c
 * Usage: wdttest <pin|pwrok|both> <timeout 5..120 s> --i-understand
 *                [--log file] [--port 0x4e]
 */

#include <sys/types.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef SIO_SIM_HEADER
#include SIO_SIM_HEADER		/* test builds: software model of the chip */
#else
static inline void
out8(unsigned short p, uint8_t v)
{
	__asm__ __volatile__("outb %0,%1" : : "a"(v), "Nd"(p));
}

static inline uint8_t
in8(unsigned short p)
{
	uint8_t v;

	__asm__ __volatile__("inb %1,%0" : "=a"(v) : "Nd"(p));
	return (v);
}

static int
open_io(void)
{
	return (open("/dev/io", O_RDWR));
}
#endif

#define	LDN_WDT		0x07
#define	LDN_ACPI	0x0a
#define	REG_LDSEL	0x07
#define	REG_LDN_EN	0x30
#define	REG_MF2		0x2b
#define	MF2_WDT_MASK	0x30	/* bits 5:4: 00 = WDTRST#, 11 = GPIO12 */
#define	REG_WDO_CONF	0xf0
#define	WDO_EN		0x80	/* WDOUT_EN */
#define	REG_WDT_CONF	0xf5
#define	WDT_STS		0x40	/* timeout seen, write 1 to clear */
#define	WDT_EN		0x20	/* counting enabled */
#define	WDT_PULSE	0x10
#define	WDT_UNIT	0x08	/* 0: seconds, 1: minutes */
#define	WDT_HACTIVE	0x04
#define	WDT_PSW_MASK	0x03
#define	WDT_PSW_125MS	0x02
#define	REG_WDT_TIME	0xf6
#define	REG_ACPI3	0xf6
#define	ACPI3_WDT_RST_EN 0x20

#define	TIMEOUT_MIN	5
#define	TIMEOUT_MAX	120
#define	WAIT_MARGIN	12	/* seconds to wait after the nominal timeout */
#define	NORESET_WAIT	8	/* seconds to wait for a reset after the flag */

struct state {
	uint8_t mf2, ldn_en, wdo, wdt, time, acpi3;
};

static unsigned int port = 0x4e;
static FILE *logfp;
static volatile sig_atomic_t stop;
static int touched;			/* registers were modified */
static struct state orig;

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Print and, if a log file was given, append and force it to disk. */
static void
say(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vprintf(fmt, ap);
	va_end(ap);
	fflush(stdout);
	if (logfp != NULL) {
		va_start(ap, fmt);
		vfprintf(logfp, fmt, ap);
		va_end(ap);
		fflush(logfp);
		fsync(fileno(logfp));
	}
}

static void
sio_enter(void)
{
	out8(port, 0x87);
	out8(port, 0x87);
}

static void
sio_exit(void)
{
	out8(port, 0xaa);
}

static uint8_t
rd(uint8_t reg)
{
	out8(port, reg);
	return (in8(port + 1));
}

static void
wr(uint8_t reg, uint8_t v)
{
	out8(port, reg);
	out8(port + 1, v);
}

static void
select_ldn(uint8_t ldn)
{
	wr(REG_LDSEL, ldn);
}

static int
chip_ok(void)
{
	int ok;

	sio_enter();
	ok = rd(0x20) == 0x07 && rd(0x21) == 0x23 &&
	    rd(0x23) == 0x19 && rd(0x24) == 0x34;
	sio_exit();
	return (ok);
}

static void
read_state(struct state *s)
{
	sio_enter();
	s->mf2 = rd(REG_MF2);
	select_ldn(LDN_WDT);
	s->ldn_en = rd(REG_LDN_EN);
	s->wdo = rd(REG_WDO_CONF);
	s->wdt = rd(REG_WDT_CONF);
	s->time = rd(REG_WDT_TIME);
	select_ldn(LDN_ACPI);
	s->acpi3 = rd(REG_ACPI3);
	sio_exit();
}

static void
show(const char *tag, const struct state *s)
{
	say("%-9s 2B=%02x  F0=%02x  F5=%02x  F6=%02x  LDN0A.F6=%02x\n", tag,
	    s->mf2, s->wdo, s->wdt, s->time, s->acpi3);
}

static void
arm(int pin, int pwrok, unsigned int timeout)
{
	sio_enter();
	select_ldn(LDN_WDT);
	if (orig.wdt & WDT_STS)		/* stale flag from an earlier timeout */
		wr(REG_WDT_CONF, (orig.wdt & ~WDT_EN) | WDT_STS);
	if (pin) {
		wr(REG_MF2, orig.mf2 & ~MF2_WDT_MASK);
		wr(REG_WDO_CONF, orig.wdo | WDO_EN);
	}
	if (pwrok) {
		select_ldn(LDN_ACPI);
		wr(REG_ACPI3, orig.acpi3 | ACPI3_WDT_RST_EN);
		select_ldn(LDN_WDT);
	}
	wr(REG_WDT_TIME, (uint8_t)timeout);
	/*
	 * seconds, 125 ms PULSE, active low (as Linux f71808e_wdt does by
	 * default). Never use level mode: a level output stays asserted and
	 * can hold the board in reset.
	 */
	wr(REG_WDT_CONF, (orig.wdt & ~(WDT_STS | WDT_UNIT | WDT_HACTIVE |
	    WDT_PSW_MASK)) | WDT_EN | WDT_PULSE | WDT_PSW_125MS);
	sio_exit();
}

/* Disarm first, then put every register back. */
static void
restore(void)
{
	sio_enter();
	select_ldn(LDN_WDT);
	wr(REG_WDT_CONF, (orig.wdt & ~WDT_EN) | WDT_STS);
	wr(REG_WDT_TIME, orig.time);
	wr(REG_WDO_CONF, orig.wdo);
	wr(REG_WDT_CONF, orig.wdt & ~(WDT_EN | WDT_STS));
	select_ldn(LDN_ACPI);
	wr(REG_ACPI3, orig.acpi3);
	wr(REG_MF2, orig.mf2);
	sio_exit();
}

static void
on_signal(int sig)
{
	(void)sig;
	stop = 1;
}

static void
usage(void)
{
	fprintf(stderr, "usage: wdttest <pin|pwrok|both> <timeout %d..%d s> "
	    "--i-understand [--log file] [--port 0x4e]\n",
	    TIMEOUT_MIN, TIMEOUT_MAX);
	exit(1);
}

int
main(int argc, char **argv)
{
	struct state cur, fin;
	const char *mode = NULL, *logname = NULL;
	unsigned int timeout = 0, t, tend, sts_at = 0;
	int i, pin, pwrok, confirmed = 0, intr, restored_ok;

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--i-understand") == 0)
			confirmed = 1;
		else if (strcmp(argv[i], "--log") == 0 && i + 1 < argc)
			logname = argv[++i];
		else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc)
			port = (unsigned int)strtoul(argv[++i], NULL, 0);
		else if (mode == NULL)
			mode = argv[i];
		else if (timeout == 0)
			timeout = (unsigned int)strtoul(argv[i], NULL, 10);
		else
			usage();
	}
	if (mode != NULL && strcmp(mode, "clear") == 0 && confirmed &&
	    timeout == 0) {
		if (open_io() < 0 || !chip_ok()) {
			fprintf(stderr, "no /dev/io or no F71889F\n");
			return (1);
		}
		/*
		 * Full reset to the state of a chip nobody has touched:
		 * counting off, timeout flag cleared, F5/F6/F0 = 0, ball 40
		 * back to GPIO12 (2Bh[5:4] = 11), PWROK reset path off.
		 */
		sio_enter();
		select_ldn(LDN_WDT);
		wr(REG_WDT_CONF, WDT_STS);	/* write 1 clears the flag */
		wr(REG_WDT_CONF, 0);
		wr(REG_WDT_TIME, 0);
		wr(REG_WDO_CONF, 0);
		select_ldn(LDN_ACPI);
		wr(REG_ACPI3, rd(REG_ACPI3) & ~ACPI3_WDT_RST_EN);
		wr(REG_MF2, rd(REG_MF2) | MF2_WDT_MASK);
		sio_exit();
		read_state(&cur);
		show("cleared:", &cur);
		return (0);
	}
	if (mode == NULL || !confirmed || timeout < TIMEOUT_MIN ||
	    timeout > TIMEOUT_MAX)
		usage();
	pin = strcmp(mode, "pin") == 0 || strcmp(mode, "both") == 0;
	pwrok = strcmp(mode, "pwrok") == 0 || strcmp(mode, "both") == 0;
	if (!pin && !pwrok)
		usage();

	if (logname != NULL && (logfp = fopen(logname, "a")) == NULL) {
		perror(logname);
		return (1);
	}
	if (open_io() < 0) {
		perror("/dev/io");
		return (1);
	}
	if (!chip_ok()) {
		fprintf(stderr, "no F71889F at 0x%x, nothing done\n", port);
		return (1);
	}

	read_state(&orig);
	show("initial:", &orig);
	if (!(orig.ldn_en & 1)) {
		say("LDN 07 is disabled, refusing\n");
		return (1);
	}
	if ((orig.wdt & WDT_EN) || (orig.wdo & WDO_EN)) {
		say("the watchdog is already armed or its output is enabled "
		    "(someone else uses it), refusing\n");
		return (1);
	}
	if (orig.wdt & WDT_STS)
		say("note: the timeout flag was already set before the test "
		    "(an earlier timeout?); it is cleared now\n");

	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);
	signal(SIGHUP, on_signal);

	say("mode %s, timeout %u s\n", mode, timeout);
	touched = 1;
	arm(pin, pwrok, timeout);
	read_state(&cur);
	show("armed:", &cur);
	say("ARMED. If the reset output reaches the reset logic this machine "
	    "resets in about %u s. Ctrl-C aborts and disarms.\n", timeout);

	tend = timeout + WAIT_MARGIN;
	for (t = 1; t <= tend && !stop; t++) {
		sleep(1);
		if (stop)
			break;
		read_state(&cur);
		say("t=%3us  F5=%02x  F6=%02x\n", t, cur.wdt, cur.time);
		if ((cur.wdt & WDT_STS) && sts_at == 0) {
			sts_at = t;
			say("t=%3us  the chip reports a watchdog timeout "
			    "(F5 bit 6)\n", t);
		}
		if (sts_at != 0 && t >= sts_at + NORESET_WAIT)
			break;
	}
	intr = stop;

	if (touched)
		restore();
	read_state(&fin);
	show("restored:", &fin);
	restored_ok = (fin.mf2 == orig.mf2 && fin.wdo == orig.wdo &&
	    fin.time == orig.time && fin.acpi3 == orig.acpi3 &&
	    (fin.wdt & ~WDT_STS) == (orig.wdt & ~WDT_STS) &&
	    !(fin.wdt & WDT_STS));
	say("registers restored: %s\n", restored_ok ? "yes" : "NO, CHECK THEM");

	if (intr)
		say("RESULT: aborted by the user, nothing learned\n");
	else if (sts_at != 0)
		say("RESULT: the chip timed out but the machine did not reset: "
		    "mode '%s' is not connected to the reset logic on this "
		    "board\n", mode);
	else
		say("RESULT: the chip never reported a timeout: the timer did "
		    "not run as expected\n");
	return (restored_ok ? 0 : 2);
}

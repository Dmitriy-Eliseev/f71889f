/*-
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Program:   f71889f
 * File:      tests/sim/sim_sio.h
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

/* Software model of the F71889F Super I/O config space, for testing wdttest.c.
 * Env: SIM_RESET = none | pin | pwrok  (which watchdog output is "wired")
 *      SIM_F5    = initial value of LDN07 reg F5 (default 0)
 *      SIM_ID    = low byte of the chip ID (default 0x23)
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static struct {
	int inited, cfg, unlock, idx, ldn;
	uint8_t g[256], l[16][256];
	int armed;
	time_t armed_at;
	const char *wired;
	int stuck_en; /* test hook: F5 bit 5 (EN) cannot be cleared */
} sim;

static void sim_dump(void)
{
	if (getenv("SIM_DUMP"))
		fprintf(stderr,
		    "MODEL at exit: 2B=%02x F0=%02x F5=%02x F6=%02x "
		    "0A.F6=%02x\n",
		    sim.g[0x2b], sim.l[7][0xf0], sim.l[7][0xf5], sim.l[7][0xf6],
		    sim.l[0xa][0xf6]);
}

static void sim_init(void)
{
	const char *e;

	if (sim.inited)
		return;
	sim.inited = 1;
	sim.g[0x20] = 0x07;
	sim.g[0x21]
	    = (e = getenv("SIM_ID")) ? (uint8_t)strtoul(e, NULL, 0) : 0x23;
	sim.g[0x23] = 0x19;
	sim.g[0x24] = 0x34;
	sim.g[0x2b] = 0x3c;
	sim.l[7][0x30] = 1;
	sim.l[7][0xf5]
	    = (e = getenv("SIM_F5")) ? (uint8_t)strtoul(e, NULL, 0) : 0;
	sim.l[0xa][0xf6] = 0x07;
	sim.wired = getenv("SIM_RESET") ? getenv("SIM_RESET") : "none";
	atexit(sim_dump);
}

static void sim_tick(void)
{
	int pin_ok, pwrok_ok;

	if (!(sim.l[7][0xf5] & 0x20)) {
		sim.armed = 0;
		return;
	}
	if (!sim.armed) {
		sim.armed = 1;
		sim.armed_at = time(NULL);
	}
	if (!(sim.l[7][0xf5] & 0x40)
	    && time(NULL) - sim.armed_at >= sim.l[7][0xf6]) {
		sim.l[7][0xf5] |= 0x40;
		pin_ok = (sim.g[0x2b] & 0x30) == 0 && (sim.l[7][0xf0] & 0x80)
		    && strcmp(sim.wired, "pin") == 0;
		pwrok_ok = (sim.l[0xa][0xf6] & 0x20)
		    && strcmp(sim.wired, "pwrok") == 0;
		if (pin_ok || pwrok_ok) {
			printf("*** SIMULATED SYSTEM RESET ***\n");
			fflush(stdout);
			_exit(0);
		}
	}
}

static inline void out8(unsigned short p, uint8_t v)
{
	sim_init();
	sim_tick();
	if (p == 0x4e) {
		if (!sim.cfg) {
			if (v == 0x87) {
				if (++sim.unlock == 2) {
					sim.cfg = 1;
					sim.unlock = 0;
				}
			} else
				sim.unlock = 0;
		} else if (v == 0xaa)
			sim.cfg = 0;
		else
			sim.idx = v;
		return;
	}
	if (p == 0x4f && sim.cfg) {
		if (sim.idx == 0x07)
			sim.ldn = v & 0xf;
		else if (sim.idx < 0x30) {
			if (sim.idx < 0x20 || sim.idx > 0x24)
				sim.g[sim.idx] = v;
		} else if (sim.ldn == 7 && sim.idx == 0xf5) {
			uint8_t cur = sim.l[7][0xf5], nv = v & ~0x40;

			if ((cur & 0x40) && !(v & 0x40))
				nv |= 0x40;
			if (sim.stuck_en)
				nv = (nv & ~0x20) | (cur & 0x20);
			sim.l[7][0xf5] = nv;
		} else
			sim.l[sim.ldn][sim.idx] = v;
	}
}

static inline uint8_t in8(unsigned short p)
{
	sim_init();
	sim_tick();
	if (p == 0x4f && sim.cfg)
		return (
		    sim.idx < 0x30 ? sim.g[sim.idx] : sim.l[sim.ldn][sim.idx]);
	return (0xff);
}

static int open_io(void)
{
	return (3);
}

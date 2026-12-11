/*-
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Program:   f71889f
 * File:      tests/drvtest.c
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

#include <stdarg.h>
#include <stdlib.h>
#define FAKE_PORTIO
#include "sim/sim_sio.h"
#include "stubs/fakekern.h"
static uint8_t hwm_idx;
static uint8_t hwm_temp[3];
static uint8_t hwm_in[9];
static uint16_t hwm_fan[3] = { 0x0fff, 0x0fff, 0x0fff };
static void setfan(int i, unsigned rpm)
{
	hwm_fan[i] = rpm ? (uint16_t)(1500000 / rpm) : 0x0fff;
}
static inline void outb(u_int p, uint8_t v)
{
	if (p == 0xa05) {
		hwm_idx = v;
		return;
	}
	out8((unsigned short)p, v);
}
static inline uint8_t inb(u_int p)
{
	if (p == 0xa05 + 1) {
		static const uint8_t id[256]
		    = { [0x5a] = 3, [0x5b] = 4, [0x5d] = 0x19, [0x5e] = 0x34 };
		if (hwm_idx >= 0x20 && hwm_idx < 0x29)
			return hwm_in[hwm_idx - 0x20];
		if (hwm_idx == 0x72 || hwm_idx == 0x74 || hwm_idx == 0x76)
			return hwm_temp[(hwm_idx - 0x72) / 2];
		if (hwm_idx == 0xa0 || hwm_idx == 0xb0 || hwm_idx == 0xc0)
			return hwm_fan[(hwm_idx - 0xa0) / 16] >> 8;
		if (hwm_idx == 0xa1 || hwm_idx == 0xb1 || hwm_idx == 0xc1)
			return hwm_fan[(hwm_idx - 0xa1) / 16] & 0xff;
		return id[hwm_idx];
	}
	return in8((unsigned short)p);
}
#define outb_hwm
#include "../f71889f.c"

static struct f71889f_softc SC;
static int nfail;
#define CHECK(c)                                                               \
	do {                                                                   \
		if (!(c)) {                                                    \
			printf("FAIL line %d: %s\n", __LINE__, #c);            \
			nfail++;                                               \
		}                                                              \
	} while (0)
void mtx_init(struct mtx *m, const char *a, const char *b, int c)
{
	(void)m;
	(void)a;
	(void)b;
	(void)c;
}
void mtx_lock(struct mtx *m)
{
	m->x++;
}
void mtx_unlock(struct mtx *m)
{
	m->x--;
}
void mtx_destroy(struct mtx *m)
{
	(void)m;
}
char *kern_getenv(const char *n)
{
	(void)n;
	return NULL;
}
void freeenv(char *p)
{
	(void)p;
}
void *device_get_softc(device_t d)
{
	(void)d;
	return &SC;
}
int device_get_unit(device_t d)
{
	(void)d;
	return 0;
}
void device_set_desc(device_t d, const char *s)
{
	(void)d;
	(void)s;
}
int device_printf(device_t d, const char *f, ...)
{
	va_list ap;
	(void)d;
	printf("  dev: ");
	va_start(ap, f);
	vprintf(f, ap);
	va_end(ap);
	return 0;
}
device_t device_find_child(device_t a, const char *b, int c)
{
	(void)a;
	(void)b;
	(void)c;
	return NULL;
}
device_t BUS_ADD_CHILD(device_t a, int b, const char *c, int d)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
	return NULL;
}
uint32_t isa_get_logicalid(device_t d)
{
	(void)d;
	return 0;
}
int bus_get_resource(device_t d, int t, int r, rman_res_t *s, rman_res_t *c)
{
	(void)d;
	(void)t;
	(void)r;
	*s = 0xa00;
	*c = 8;
	return 0;
}
int bus_set_resource(device_t d, int t, int r, rman_res_t s, rman_res_t c)
{
	(void)d;
	(void)t;
	(void)r;
	(void)s;
	(void)c;
	return 0;
}
struct resource *bus_alloc_resource_any(device_t d, int t, int *r, u_int f)
{
	(void)d;
	(void)t;
	(void)r;
	(void)f;
	return NULL;
}
int bus_release_resource(device_t d, int t, int r, struct resource *x)
{
	(void)d;
	(void)t;
	(void)r;
	(void)x;
	return 0;
}
struct sysctl_oid *device_get_sysctl_tree(device_t d)
{
	(void)d;
	return NULL;
}
void sysctl_ctx_init(struct sysctl_ctx_list *c)
{
	(void)c;
}
int sysctl_ctx_free(struct sysctl_ctx_list *c)
{
	(void)c;
	return 0;
}
int fake_newval;
int sysctl_handle_int(SYSCTL_HANDLER_ARGS)
{
	(void)oidp;
	(void)arg2;
	if (req->newptr)
		*(int *)arg1 = fake_newval;
	return 0;
}
struct sysctl_oid *SYSCTL_ADD_PROC(struct sysctl_ctx_list *a,
    struct sysctl_oid_list *b, int c, const char *d, int e, void *f, intmax_t g,
    int (*h)(SYSCTL_HANDLER_ARGS), const char *i, const char *j)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
	(void)e;
	(void)f;
	(void)g;
	(void)h;
	(void)i;
	(void)j;
	return NULL;
}
struct sysctl_oid *SYSCTL_ADD_INT(struct sysctl_ctx_list *a,
    struct sysctl_oid_list *b, int c, const char *d, int e, int *f, int g,
    const char *h)
{
	(void)a;
	(void)b;
	(void)c;
	(void)d;
	(void)e;
	(void)f;
	(void)g;
	(void)h;
	return NULL;
}
int hz = 1000;
static void (*co_fn)(void *);
static void *co_arg;
static int co_resched;
void callout_init_mtx(struct callout *c, struct mtx *m, int f)
{
	(void)c;
	(void)m;
	(void)f;
}
int callout_reset(struct callout *c, int t, void (*fn)(void *), void *a)
{
	(void)c;
	(void)t;
	co_fn = fn;
	co_arg = a;
	co_resched++;
	return 0;
}
int callout_drain(struct callout *c)
{
	(void)c;
	co_fn = NULL;
	return 0;
}
static char ev[64][160];
static int nev;
void devctl_notify(
    const char *sy, const char *sub, const char *t, const char *d)
{
	snprintf(ev[nev++ & 63], 160, "%s/%s/%s %s", sy, sub, t, d);
	printf("  devctl: %s/%s %s %s\n", sy, sub, t, d);
}
static struct {
	const char *n;
	int v;
} tun[16];
static int ntun;
void TUNABLE_INT_FETCH(const char *n, int *v)
{
	for (int i = 0; i < ntun; i++)
		if (!strcmp(tun[i].n, n))
			*v = tun[i].v;
}
int bootverbose;
void DELAY(int u)
{
	(void)u;
}
int fake_sysctl_wdt_enable;
static fake_wd_fn cb;
static void *cbarg;
static void (*sdfn)(void *, int);
static void *sdarg;
eventhandler_tag fake_eh_register(int l, void *f, void *a)
{
	if (l == 0) {
		cb = (fake_wd_fn)f;
		cbarg = a;
	} else {
		sdfn = (void (*)(void *, int))f;
		sdarg = a;
	}
	return (void *)1;
}
void fake_eh_deregister(int l, eventhandler_tag t)
{
	(void)t;
	if (l == 0)
		cb = NULL;
	else
		sdfn = NULL;
}

static void kick(u_int cmd)
{
	int e = 99;
	cb(cbarg, cmd, &e);
	printf("  cmd %u -> error %d\n", cmd, e);
}
#define F5 sim.l[7][0xf5]
#define F6 sim.l[7][0xf6]
#define F0 sim.l[7][0xf0]
#define MF2 sim.g[0x2b]

int main(void)
{
	device_t d = (device_t)&SC;
	int e;

	sim_init();
	sim.l[4][0x30] = 1;
	sim.l[4][0x60] = 0x0a;
	sim.l[4][0x61] = 0x00;

	printf("== 1: disabled by default ==\n");
	CHECK(f71889f_attach(d) == 0);
	CHECK(cb == NULL);
	CHECK(F5 == 0 && F0 == 0 && MF2 == 0x3c);
	CHECK(f71889f_detach(d) == 0);

	printf("== 2: enable=1 on unknown board refused ==\n");
	f71889f_wdt_enable = 1;
	CHECK(f71889f_attach(d) == 0);
	CHECK(cb == NULL);
	CHECK(f71889f_detach(d) == 0);

	printf("== 3: enable=2, arm 18 s, kick, disarm ==\n");
	f71889f_wdt_enable = 2;
	CHECK(f71889f_attach(d) == 0);
	CHECK(cb != NULL);
	kick(34); /* 2^34 ns = 17.2 s -> 18 s */
	CHECK(F5 == 0x32);
	CHECK(F6 == 18);
	CHECK((MF2 & 0x30) == 0);
	CHECK(F0 == 0x80);
	CHECK(SC.wdt_armed == 1);
	F6 = 5;
	kick(34);
	CHECK(F6 == 18);
	kick(0);
	CHECK(F5 == 0);
	CHECK(F6 == 0);
	CHECK(F0 == 0);
	CHECK(MF2 == 0x3c);
	CHECK(SC.wdt_armed == 0);

	printf("== 4: long timeout in minutes (2^38 ns = 275 s -> 5 min) ==\n");
	kick(38);
	CHECK(F5 == (0x32 | 0x08));
	CHECK(F6 == 5);
	printf("== 5: too long (2^45) leaves error untouched ==\n");
	kick(0);
	{
		int er = 99;
		cb(cbarg, 45, &er);
		CHECK(er == 99);
		CHECK(F5 == 0);
	}
	printf("== 6: sub-second request rounds up to 1 s ==\n");
	kick(20);
	CHECK(F6 == 1);
	CHECK(F5 == 0x32);

	printf("== 7: shutdown disarms ==\n");
	f71889f_shutdown(d);
	CHECK(F5 == 0);
	CHECK(F0 == 0);
	CHECK(MF2 == 0x3c);
	CHECK(SC.wdt_armed == 0);

	printf("== 8: suspend disarms, kick while suspended is ignored, re-arm "
	       "after resume ==\n");
	SC.wdt_shutdown = 0; /* test 7 went through the real "final" step; a
				real machine never comes back */
	kick(34);
	CHECK(SC.wdt_armed == 1);
	f71889f_suspend(d);
	CHECK(F5 == 0);
	CHECK(MF2 == 0x3c);
	CHECK(SC.wdt_armed == 0);
	{
		int er = 99;
		cb(cbarg, 34, &er);
		CHECK(er == 99);
		CHECK(F5 == 0);
	}
	f71889f_resume(d);
	kick(34);
	CHECK(F5 == 0x32);

	printf("== 9: detach while armed stops it ==\n");
	CHECK(f71889f_detach(d) == 0);
	CHECK(F5 == 0);
	CHECK(F0 == 0);
	CHECK(MF2 == 0x3c);
	CHECK(cb == NULL);

	printf("== 10: stale state after a watchdog reset (F5=52, F0=80) ==\n");
	F5 = 0x52;
	F0 = 0x80;
	CHECK(f71889f_attach(d) == 0);
	CHECK(F5 == 0);
	CHECK(F0 == 0);
	CHECK(f71889f_detach(d) == 0);

	printf("== 11: timer left running (F5=32) is stopped ==\n");
	F6 = 100;
	F5 = 0x32;
	F0 = 0x80;
	CHECK(f71889f_attach(d) == 0);
	CHECK(F5 == 0);
	CHECK(F0 == 0);
	CHECK(f71889f_detach(d) == 0);

	printf("== 13: threshold level function ==\n");
	CHECK(f71889f_thr_level(0, 54, 55, 65) == 0);
	CHECK(f71889f_thr_level(0, 55, 55, 65) == 1);
	CHECK(f71889f_thr_level(1, 53, 55, 65) == 1);
	CHECK(f71889f_thr_level(1, 52, 55, 65) == 0);
	CHECK(f71889f_thr_level(1, 65, 55, 65) == 2);
	CHECK(f71889f_thr_level(2, 63, 55, 65) == 2);
	CHECK(f71889f_thr_level(2, 62, 55, 65) == 1);
	CHECK(f71889f_thr_level(2, 52, 55, 65) == 0);
	CHECK(f71889f_thr_level(0, 90, 0, 0) == 0);
	CHECK(f71889f_thr_level(0, 70, 0, 65) == 2);
	CHECK(f71889f_thr_level(0, 60, 55, 0) == 1);

	printf("== 14: polling and events ==\n");
	sim.l[7][0x30] = 1;
	F5 = 0;
	F6 = 0;
	F0 = 0;
	MF2 = 0x3c;
	f71889f_wdt_enable = 0;
	tun[ntun].n = "hw.f71889f.temp0_warn";
	tun[ntun++].v = 55;
	tun[ntun].n = "hw.f71889f.temp0_crit";
	tun[ntun++].v = 65;
	tun[ntun].n = "hw.f71889f.temp1_warn";
	tun[ntun++].v = 70;
	tun[ntun].n = "hw.f71889f.temp1_crit";
	tun[ntun++].v = 60;
	co_resched = 0;
	CHECK(f71889f_attach(d) == 0);
	CHECK(co_fn != NULL && co_resched == 1);
	CHECK(SC.temp_warn[0] == 55 && SC.temp_crit[0] == 65);
	CHECK(SC.temp_warn[1] == 0 && SC.temp_crit[1] == 0);
	hwm_temp[0] = 40;
	hwm_temp[1] = 90;
	hwm_temp[2] = 90;
	nev = 0;
	co_fn(co_arg);
	CHECK(nev == 0);
	hwm_temp[0] = 56;
	co_fn(co_arg);
	CHECK(nev == 0); /* debounce: one poll is not enough */
	co_fn(co_arg);
	CHECK(nev == 1 && strstr(ev[0], "TEMP_WARN")
	    && strstr(ev[0], "sensor=temp0 temp=56 warn=55 crit=65"));
	co_fn(co_arg);
	CHECK(nev == 1);
	hwm_temp[0] = 53;
	co_fn(co_arg);
	CHECK(nev == 1);
	hwm_temp[0] = 51;
	co_fn(co_arg);
	CHECK(nev == 2 && strstr(ev[1], "TEMP_OK"));
	hwm_temp[0] = 66;
	co_fn(co_arg);
	CHECK(nev == 2);
	co_fn(co_arg);
	CHECK(nev == 3 && strstr(ev[2], "TEMP_CRIT"));
	for (int k = 0; k < 5; k++)
		co_fn(co_arg);
	CHECK(nev == 3);
	co_fn(co_arg);
	CHECK(nev == 4 && strstr(ev[3], "TEMP_CRIT"));
	hwm_temp[0] = 63;
	co_fn(co_arg);
	CHECK(nev == 4);
	hwm_temp[0] = 62;
	co_fn(co_arg);
	CHECK(nev == 5 && strstr(ev[4], "TEMP_WARN"));
	hwm_temp[0] = 0x80;
	co_fn(co_arg);
	CHECK(nev == 6 && strstr(ev[5], "TEMP_FAIL")
	    && strstr(ev[5], "sensor=temp0"));
	co_fn(co_arg);
	CHECK(nev == 6); /* reported once */
	hwm_temp[0] = 20;
	co_fn(co_arg);
	CHECK(nev == 7 && strstr(ev[6], "TEMP_OK"));
	hwm_temp[0] = 0x80;
	co_fn(co_arg);
	CHECK(
	    nev == 8 && strstr(ev[7], "TEMP_FAIL")); /* again after recovery */
	hwm_temp[0] = 20;
	co_fn(co_arg);
	hwm_temp[1] = 0x80;
	co_fn(co_arg);
	CHECK(nev == 8); /* no thresholds on temp1: silent */
	hwm_temp[1] = 90;
	SC.suspended = 1;
	nev = 0;
	hwm_temp[0] = 99;
	co_fn(co_arg);
	CHECK(nev == 0);
	SC.suspended = 0;

	printf("== 15: threshold sysctls ==\n");
	{
		struct sysctl_req rq = { (void *)1 };
		int idx;
#define SETTHR(i, k, v)                                                        \
	(fake_newval = (v), f71889f_sysctl_thr(NULL, &SC, (i) * 2 + (k), &rq))
		CHECK(SETTHR(2, 0, 3331) == 0 && SC.temp_warn[2] == 60);
		CHECK(SETTHR(2, 1, 3331) == EINVAL && SC.temp_crit[2] == 0);
		CHECK(SETTHR(2, 1, 3431) == 0 && SC.temp_crit[2] == 70);
		CHECK(SETTHR(2, 0, 3431) == EINVAL && SC.temp_warn[2] == 60);
		CHECK(SETTHR(2, 0, 0) == 0 && SC.temp_warn[2] == 0);
		CHECK(SETTHR(2, 0, 3331 + 4) == 0
		    && SC.temp_warn[2] == 60); /* 60.4 C rounds to 60 */
		CHECK(SETTHR(2, 0, 4031) == EINVAL); /* 130 C */

		CHECK(SETTHR(2, 0, 2731) == 0
		    && SC.temp_warn[2] == 0); /* 0C = off */
		CHECK(SETTHR(2, 0, 3331) == 0 && SC.temp_warn[2] == 60);
		CHECK(SETTHR(2, 0, 2701) == 0
		    && SC.temp_warn[2] == 0); /* below 0C = off too */
		CHECK(SETTHR(2, 0, 2732) == 0
		    && SC.temp_warn[2] == 0); /* sysctl(8) turns 0C into 2732 */
		CHECK(SETTHR(2, 0, 2735) == 0 && SC.temp_warn[2] == 0);
		CHECK(SETTHR(2, 0, 2736) == 0
		    && SC.temp_warn[2] == 1); /* 0.5 C rounds to 1 */
		CHECK(SETTHR(2, 0, 3332) == 0
		    && SC.temp_warn[2]
			== 60); /* 60C as typed through sysctl(8) */
		CHECK(SETTHR(2, 0, 0) == 0 && SC.temp_warn[2] == 0);
		(void)idx;
	}
	/* changing a threshold re-arms the level */
	/* switching a threshold off during an alarm ends it with TEMP_OK on the
	 * next poll */
	{
		struct sysctl_req rq = { (void *)1 };
		hwm_temp[2] = 24;
		hwm_temp[0] = 20;
		hwm_temp[1] = 90;
		SC.temp_level[2] = 0;
		SC.temp_warn[2] = 0;
		SC.temp_crit[2] = 0;
		fake_newval = 2931;
		CHECK(f71889f_sysctl_thr(NULL, &SC, 4, &rq)
		    == 0); /* warn = 20C */
		nev = 0;
		co_fn(co_arg);
		CHECK(nev == 0);
		co_fn(co_arg);
		CHECK(nev == 1 && strstr(ev[0], "TEMP_WARN")
		    && strstr(ev[0], "sensor=temp2"));
		fake_newval = 0;
		CHECK(f71889f_sysctl_thr(NULL, &SC, 4, &rq) == 0); /* off */
		co_fn(co_arg);
		CHECK(nev == 2 && strstr(ev[1], "TEMP_OK"));
		co_fn(co_arg);
		CHECK(nev == 2);
	}
	{
		struct sysctl_req rq = { NULL };
		(void)rq;
	}
	CHECK(f71889f_detach(d) == 0);
	CHECK(co_fn == NULL);

	printf(
	    "== 16: shutdown_final stops the timer and blocks re-arming ==\n");
	f71889f_wdt_enable = 2;
	CHECK(f71889f_attach(d) == 0);
	CHECK(cb != NULL && sdfn != NULL);
	kick(34);
	CHECK(F5 == 0x32);
	sdfn(sdarg, 0);
	CHECK(F5 == 0 && F0 == 0 && MF2 == 0x3c && SC.wdt_armed == 0);
	{
		int er = 99;
		cb(cbarg, 34, &er);
		CHECK(er == 99);
		CHECK(F5 == 0 && F0 == 0 && MF2 == 0x3c);
	}
	CHECK(f71889f_detach(d) == 0);
	CHECK(sdfn == NULL && cb == NULL);

	printf("== 17: watchdog not enabled: foreign state is only reported, "
	       "not touched ==\n");
	f71889f_wdt_enable = 0;
	F6 = 100;
	F5 = 0x32;
	F0 = 0x80;
	CHECK(f71889f_attach(d) == 0);
	CHECK(cb == NULL && sdfn == NULL);
	CHECK(F5 == 0x32 && F0 == 0x80);
	CHECK(f71889f_detach(d) == 0);
	F5 = 0;
	F0 = 0;
	F6 = 0;
	sim.l[7][0x30] = 1;

	printf("== 18: fan alarms ==\n");
	CHECK(f71889f_fan_is_low(0, 799, 800) == 1);
	CHECK(f71889f_fan_is_low(0, 800, 800) == 0);
	CHECK(f71889f_fan_is_low(1, 900, 800)
	    == 1); /* stays low until 800 + 10% + 50 */
	CHECK(f71889f_fan_is_low(1, 930, 800) == 0);
	CHECK(f71889f_fan_is_low(1, 0, 0) == 0); /* not watched */
	f71889f_wdt_enable = 0;
	tun[ntun].n = "hw.f71889f.fan0_required";
	tun[ntun++].v = 1;
	tun[ntun].n = "hw.f71889f.fan1_min";
	tun[ntun++].v = 800;
	hwm_temp[0] = hwm_temp[1] = hwm_temp[2] = 20;
	setfan(0, 1500);
	setfan(1, 2000);
	setfan(2, 0);
	CHECK(f71889f_attach(d) == 0);
	CHECK(SC.fan_required[0] == 1 && SC.fan_required[1] == 0
	    && SC.fan_min[1] == 800);
	nev = 0;
	co_fn(co_arg);
	co_fn(co_arg);
	CHECK(nev == 0); /* all fine, fan2 absent and not watched */
	setfan(1, 500);
	co_fn(co_arg);
	CHECK(nev == 0); /* first low poll: debounce */
	co_fn(co_arg);
	CHECK(nev == 1 && strstr(ev[0], "FAN_LOW")
	    && strstr(ev[0], "sensor=fan1 rpm=500 min=800 required=0"));
	for (int k = 0; k < 5; k++)
		co_fn(co_arg);
	CHECK(nev == 1);
	co_fn(co_arg);
	CHECK(nev == 2 && strstr(ev[1], "FAN_LOW")); /* repeated after 30 s */
	setfan(1, 900);
	co_fn(co_arg);
	CHECK(nev == 2); /* above the limit but inside hysteresis */
	setfan(1, 1000);
	co_fn(co_arg);
	CHECK(nev == 3 && strstr(ev[2], "FAN_OK")
	    && strstr(ev[2], "sensor=fan1"));
	/* required CPU fan stops */
	setfan(0, 0);
	co_fn(co_arg);
	CHECK(nev == 3);
	co_fn(co_arg);
	CHECK(nev == 4 && strstr(ev[3], "FAN_LOW")
	    && strstr(ev[3], "sensor=fan0 rpm=0 min=1 required=1"));
	setfan(0, 40);
	co_fn(co_arg);
	CHECK(nev
	    == 4); /* below ~366 RPM the counter overflows: reads as stopped */
	setfan(0, 400);
	co_fn(co_arg);
	CHECK(nev == 5 && strstr(ev[4], "FAN_OK")
	    && strstr(ev[4], "sensor=fan0"));
	/* a one-poll glitch never alarms, and does not count towards the next
	 * one */
	setfan(0, 0);
	co_fn(co_arg);
	setfan(0, 1500);
	co_fn(co_arg);
	setfan(0, 0);
	co_fn(co_arg);
	setfan(0, 1500);
	co_fn(co_arg);
	CHECK(nev == 5);
	/* optional fan2: absent, limit set -> silent until it has been seen */
	{
		struct sysctl_req rq = { (void *)1 };
		fake_newval = 600;
		CHECK(f71889f_sysctl_fancfg(NULL, &SC, 4, &rq) == 0
		    && SC.fan_min[2] == 600);
		co_fn(co_arg);
		co_fn(co_arg);
		co_fn(co_arg);
		CHECK(nev == 5);
		setfan(2, 1000);
		co_fn(co_arg);
		CHECK(nev == 5 && SC.fan_seen[2] == 1);
		setfan(2, 0);
		co_fn(co_arg);
		CHECK(nev == 5);
		co_fn(co_arg);
		CHECK(nev == 6 && strstr(ev[5], "FAN_LOW")
		    && strstr(ev[5], "sensor=fan2 rpm=0 min=600 required=0"));
		/* switching the limit off during the alarm ends it with FAN_OK
		 */
		fake_newval = 0;
		CHECK(f71889f_sysctl_fancfg(NULL, &SC, 4, &rq) == 0);
		co_fn(co_arg);
		CHECK(nev == 7 && strstr(ev[6], "FAN_OK")
		    && strstr(ev[6], "sensor=fan2"));
		/* validation */
		fake_newval = -1;
		CHECK(f71889f_sysctl_fancfg(NULL, &SC, 4, &rq) == EINVAL);
		fake_newval = 30001;
		CHECK(f71889f_sysctl_fancfg(NULL, &SC, 4, &rq) == EINVAL);
		fake_newval = 2;
		CHECK(f71889f_sysctl_fancfg(NULL, &SC, 5, &rq) == EINVAL);
		fake_newval = 0;
		CHECK(f71889f_sysctl_fancfg(NULL, &SC, 1, &rq) == 0
		    && SC.fan_required[0] == 0);
		setfan(0, 0);
		co_fn(co_arg);
		co_fn(co_arg);
		CHECK(nev == 7); /* no longer required: not watched */
	}
	CHECK(f71889f_detach(d) == 0);

	printf("== 19: voltage alarms ==\n");
	CHECK(f71889f_in_mv(100, 1000) == 800
	    && f71889f_in_mv(255, 100000) == 204000);
	CHECK(f71889f_in_level(0, 2999, 3000, 3600, 1000) == IN_LEVEL_LOW);
	CHECK(f71889f_in_level(0, 3000, 3000, 3600, 1000) == IN_LEVEL_OK);
	CHECK(f71889f_in_level(IN_LEVEL_LOW, 3020, 3000, 3600, 1000)
	    == IN_LEVEL_LOW); /* hysteresis 30 mV */
	CHECK(f71889f_in_level(IN_LEVEL_LOW, 3030, 3000, 3600, 1000)
	    == IN_LEVEL_OK);
	CHECK(f71889f_in_level(0, 3601, 3000, 3600, 1000) == IN_LEVEL_HIGH);
	CHECK(f71889f_in_level(IN_LEVEL_HIGH, 3570, 3000, 3600, 1000)
	    == IN_LEVEL_HIGH);
	CHECK(f71889f_in_level(IN_LEVEL_HIGH, 3564, 3000, 3600, 1000)
	    == IN_LEVEL_OK);
	CHECK(f71889f_in_level(0, 0, 0, 0, 1000) == IN_LEVEL_OK); /* off */
	CHECK(f71889f_in_level(0, 9999, 3000, 0, 1000)
	    == IN_LEVEL_OK); /* only min set */
	CHECK(f71889f_in_level(0, 100, 0, 3000, 1000)
	    == IN_LEVEL_OK); /* only max set */
	/* coarse input (x11: 88 mV step): hysteresis is one step */
	CHECK(f71889f_in_level(IN_LEVEL_LOW, 10850, 10800, 13200, 11000)
	    == IN_LEVEL_LOW);
	CHECK(f71889f_in_level(IN_LEVEL_LOW, 10910, 10800, 13200, 11000)
	    == IN_LEVEL_OK);
	ntun = 0;
	tun[ntun].n = "hw.f71889f.in0_min";
	tun[ntun++].v = 1000;
	tun[ntun].n = "hw.f71889f.in0_max";
	tun[ntun++].v = 1600;
	tun[ntun].n = "hw.f71889f.in1_min";
	tun[ntun++].v = 5000;
	tun[ntun].n = "hw.f71889f.in1_max";
	tun[ntun++].v = 4000; /* min >= max: ignored */
	tun[ntun].n = "hw.f71889f.in2_max";
	tun[ntun++].v = 999999; /* out of range */
	memset(hwm_in, 0, sizeof(hwm_in));
	hwm_in[0] = 175;
	hwm_in[0] = 200;
	CHECK(f71889f_attach(d) == 0);
	CHECK(SC.in_min[0] == 1000 && SC.in_max[0] == 1600);
	CHECK(SC.in_min[1] == 0 && SC.in_max[1] == 0 && SC.in_max[2] == 0);
	hwm_in[0] = 175; /* 1400 mV */
	nev = 0;
	co_fn(co_arg);
	co_fn(co_arg);
	CHECK(nev == 0); /* in1 reads 0 but has no limits */
	hwm_in[0] = 100; /* 800 mV */
	co_fn(co_arg);
	CHECK(nev == 0); /* debounce */
	co_fn(co_arg);
	CHECK(nev == 1 && strstr(ev[0], "VOLT_LOW")
	    && strstr(ev[0], "sensor=in0 mv=800 min=1000 max=1600"));
	for (int k = 0; k < 5; k++)
		co_fn(co_arg);
	CHECK(nev == 1);
	co_fn(co_arg);
	CHECK(nev == 2 && strstr(ev[1], "VOLT_LOW")); /* repeat after 30 s */
	hwm_in[0] = 127;
	co_fn(co_arg);
	CHECK(nev == 3 && strstr(ev[2], "VOLT_OK") && strstr(ev[2], "mv=1016"));
	hwm_in[0] = 205; /* 1640 mV */
	co_fn(co_arg);
	CHECK(nev == 3);
	co_fn(co_arg);
	CHECK(nev == 4 && strstr(ev[3], "VOLT_HIGH"));
	/* LOW straight to HIGH is one event of the new kind */
	hwm_in[0] = 175;
	co_fn(co_arg);
	CHECK(nev == 5 && strstr(ev[4], "VOLT_OK"));
	/* a one-poll glitch never alarms */
	hwm_in[0] = 100;
	co_fn(co_arg);
	hwm_in[0] = 175;
	co_fn(co_arg);
	hwm_in[0] = 100;
	co_fn(co_arg);
	hwm_in[0] = 175;
	co_fn(co_arg);
	CHECK(nev == 5);
	{
		struct sysctl_req rq = { (void *)1 };
		/* validation: min < max, range */
		fake_newval = 1600;
		CHECK(f71889f_sysctl_inlim(NULL, &SC, 0, &rq) == EINVAL);
		fake_newval = 1000;
		CHECK(f71889f_sysctl_inlim(NULL, &SC, 1, &rq) == EINVAL);
		fake_newval = -1;
		CHECK(f71889f_sysctl_inlim(NULL, &SC, 0, &rq) == EINVAL);
		fake_newval = 300001;
		CHECK(f71889f_sysctl_inlim(NULL, &SC, 1, &rq) == EINVAL);
		fake_newval = 0;
		CHECK(f71889f_sysctl_inlim(NULL, &SC, 0, &rq) == 0
		    && SC.in_min[0] == 0);
		fake_newval = 1000;
		CHECK(f71889f_sysctl_inlim(NULL, &SC, 0, &rq) == 0
		    && SC.in_min[0] == 1000);
		/* limits set at run time on a free input; switching off during
		 * the alarm ends it */
		fake_newval = 1000;
		CHECK(
		    f71889f_sysctl_inlim(NULL, &SC, 2, &rq) == 0); /* in1_min */
		hwm_in[1] = 10; /* 80 mV */
		nev = 0;
		co_fn(co_arg);
		co_fn(co_arg);
		CHECK(nev == 1 && strstr(ev[0], "VOLT_LOW")
		    && strstr(ev[0], "sensor=in1"));
		fake_newval = 0;
		CHECK(f71889f_sysctl_inlim(NULL, &SC, 2, &rq) == 0);
		co_fn(co_arg);
		CHECK(nev == 2 && strstr(ev[1], "VOLT_OK")
		    && strstr(ev[1], "sensor=in1"));
		co_fn(co_arg);
		co_fn(co_arg);
		CHECK(nev == 2);
	}
	CHECK(f71889f_detach(d) == 0);
	ntun = 0;

	printf("== 20: review fixes ==\n");
	ntun = 0;
	memset(hwm_in, 0, sizeof(hwm_in));
	tun[ntun].n = "hw.f71889f.temp0_warn";
	tun[ntun++].v = 55;
	tun[ntun].n = "hw.f71889f.temp0_crit";
	tun[ntun++].v = 65;
	tun[ntun].n = "hw.f71889f.in0_min";
	tun[ntun++].v = -1; /* -1 is reported, not ignored silently */
	f71889f_wdt_enable = 2;
	sim.l[7][0x30] = 1;
	CHECK(f71889f_attach(d) == 0);
	CHECK(SC.in_min[0] == 0);
	hwm_temp[0] = 30;
	hwm_temp[1] = hwm_temp[2] = 20;
	nev = 0;
	co_fn(co_arg);
	CHECK(nev == 0);
	/* a single bad sample above crit is not an alarm, and the count starts
	 * over */
	hwm_temp[0] = 99;
	co_fn(co_arg);
	CHECK(nev == 0);
	hwm_temp[0] = 30;
	co_fn(co_arg);
	CHECK(nev == 0);
	hwm_temp[0] = 99;
	co_fn(co_arg);
	CHECK(nev == 0);
	hwm_temp[0] = 30;
	co_fn(co_arg);
	CHECK(nev == 0);
	/* an invalid reading in between also starts it over */
	hwm_temp[0] = 99;
	co_fn(co_arg);
	hwm_temp[0] = 0x80;
	co_fn(co_arg);
	hwm_temp[0] = 99;
	co_fn(co_arg);
	CHECK(nev == 1 && strstr(ev[0], "TEMP_FAIL"));
	co_fn(co_arg);
	CHECK(nev == 2 && strstr(ev[1], "TEMP_CRIT"));
	hwm_temp[0] = 30;
	co_fn(co_arg);
	CHECK(nev == 3 && strstr(ev[2], "TEMP_OK"));
	/* suspend / resume: counters cleared, grace period, no alarm on the
	 * first polls */
	setfan(0, 1500);
	tun[0].n = "none";
	SC.fan_required[0] = 1;
	SC.fan_cnt[0] = 1;
	SC.temp_cnt[1] = 1;
	CHECK(f71889f_suspend(d) == 0);
	CHECK(f71889f_resume(d) == 0);
	CHECK(SC.fan_cnt[0] == 0 && SC.temp_cnt[1] == 0
	    && SC.grace == RESUME_GRACE_POLLS && !SC.failed);
	nev = 0;
	setfan(0, 0); /* fan reads 0 while spinning up */
	for (int k = 0; k < RESUME_GRACE_POLLS; k++) {
		co_fn(co_arg);
		CHECK(nev == 0);
	}
	setfan(0, 1500);
	co_fn(co_arg);
	co_fn(co_arg);
	CHECK(nev == 0);
	/* a dead monitor after resume sends MONITOR_FAIL */
	sim.g[0x21] = 0x00;
	nev = 0;
	CHECK(f71889f_suspend(d) == 0);
	CHECK(f71889f_resume(d) == 0);
	CHECK(SC.failed == 1 && nev == 1 && strstr(ev[0], "MONITOR_FAIL")
	    && strstr(ev[0], "unit=0"));
	sim.g[0x21] = 0x23;
	/* LDN 7 disabled by the firmware is reported on resume */
	SC.failed = 0;
	sim.l[7][0x30] = 0;
	CHECK(f71889f_suspend(d) == 0);
	CHECK(f71889f_resume(d) == 0 && SC.wdt_avail == 0);
	sim.l[7][0x30] = 1;
	CHECK(f71889f_detach(d) == 0);
	/* the timer cannot be stopped: reported, wdt_armed stays set, a later
	 * call can retry */
	f71889f_wdt_enable = 2;
	ntun = 0;
	CHECK(f71889f_attach(d) == 0);
	kick(34);
	CHECK(SC.wdt_armed == 1);
	sim.stuck_en = 1;
	CHECK(f71889f_wdt_stop_locked(&SC) == EIO && SC.wdt_armed == 1);
	sim.stuck_en = 0;
	CHECK(f71889f_wdt_stop_locked(&SC) == 0 && SC.wdt_armed == 0);
	CHECK(f71889f_detach(d) == 0);
	ntun = 0;

	printf("== 12: HWM LDN disabled / LDN7 disabled ==\n");
	sim.l[7][0x30] = 0;
	CHECK(f71889f_attach(d) == 0);
	CHECK(cb == NULL);
	CHECK(f71889f_detach(d) == 0);
	(void)e;
	printf("%s (%d failures)\n", nfail ? "FAILED" : "ALL OK", nfail);
	return nfail != 0;
}

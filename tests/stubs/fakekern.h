/*-
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Program:   f71889f
 * File:      tests/stubs/fakekern.h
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

/* Minimal stand-ins for the FreeBSD kernel API, used only for a type/syntax
 * check. */
#ifndef FAKEKERN_H
#define FAKEKERN_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

typedef unsigned int u_int;
typedef uintmax_t rman_res_t;
typedef struct device *device_t;
struct resource;
struct sysctl_oid;
struct sysctl_oid_list;
struct sysctl_ctx_list {
	int dummy;
};
struct sysctl_req {
	void *newptr;
};
struct mtx {
	int x;
};

#define nitems(x) (sizeof((x)) / sizeof((x)[0]))

/* port I/O */
#ifndef FAKE_PORTIO
static inline void outb(u_int p, uint8_t v)
{
	(void)p;
	(void)v;
}
static inline uint8_t inb(u_int p)
{
	(void)p;
	return (0);
}
#endif

/* mutex */
#define MTX_DEF 0
void mtx_init(struct mtx *, const char *, const char *, int);
void mtx_lock(struct mtx *);
void mtx_unlock(struct mtx *);
void mtx_destroy(struct mtx *);

/* env */
char *kern_getenv(const char *);
void freeenv(char *);

/* newbus */
typedef struct device_method {
	int id;
	void *func;
} device_method_t;
typedef struct driver {
	const char *name;
	device_method_t *methods;
	size_t size;
} driver_t;
#define DEVMETHOD(n, f)                                                        \
	{                                                                      \
		0, (void *)(f)                                                 \
	}
#define DEVMETHOD_END                                                          \
	{                                                                      \
		0, NULL                                                        \
	}
#define DRIVER_MODULE(a, b, c, d, e)
#define MODULE_VERSION(a, b)
#define SYS_RES_IOPORT 4
#define RF_ACTIVE 0x2
#define BUS_PROBE_DEFAULT (-20)
#define ISA_ORDER_SPECULATIVE 1
void *device_get_softc(device_t);
int device_get_unit(device_t);
void device_set_desc(device_t, const char *);
int device_printf(device_t, const char *, ...)
    __attribute__((format(printf, 2, 3)));
device_t device_find_child(device_t, const char *, int);
device_t BUS_ADD_CHILD(device_t, int, const char *, int);
uint32_t isa_get_logicalid(device_t);
int bus_get_resource(device_t, int, int, rman_res_t *, rman_res_t *);
int bus_set_resource(device_t, int, int, rman_res_t, rman_res_t);
struct resource *bus_alloc_resource_any(device_t, int, int *, u_int);
int bus_release_resource(device_t, int, int, struct resource *);

/* sysctl */
#define SYSCTL_HANDLER_ARGS                                                    \
	struct sysctl_oid *oidp, void *arg1, intmax_t arg2,                    \
	    struct sysctl_req *req
#define OID_AUTO (-1)
#define CTLTYPE_INT 2
#define CTLTYPE_UINT 6
#define CTLFLAG_RD 0x80000000u
#define CTLFLAG_RW 0xc0000000u
#define CTLFLAG_MPSAFE 0x00040000u
#define SYSCTL_CHILDREN(oid) ((struct sysctl_oid_list *)(oid))
struct sysctl_oid *device_get_sysctl_tree(device_t);
void sysctl_ctx_init(struct sysctl_ctx_list *);
int sysctl_ctx_free(struct sysctl_ctx_list *);
int sysctl_handle_int(SYSCTL_HANDLER_ARGS);
struct sysctl_oid *SYSCTL_ADD_PROC(struct sysctl_ctx_list *,
    struct sysctl_oid_list *, int, const char *, int, void *, intmax_t,
    int (*)(SYSCTL_HANDLER_ARGS), const char *, const char *);
extern int bootverbose;
void DELAY(int);

#define CTLFLAG_RDTUN 0x80000100u
#define _hw 0
#define _hw_f71889f 0
#define SYSCTL_NODE(parent, nbr, name, flags, handler, descr)                  \
	int fake_node_##name
#define SYSCTL_INT(parent, nbr, name, flags, ptr, val, descr)                  \
	extern int fake_sysctl_##name
struct sysctl_oid *SYSCTL_ADD_INT(struct sysctl_ctx_list *,
    struct sysctl_oid_list *, int, const char *, int, int *, int, const char *);
/* callout, devctl, tunables */
struct callout {
	int dummy;
};
extern int hz;
void callout_init_mtx(struct callout *, struct mtx *, int);
int callout_reset(struct callout *, int, void (*)(void *), void *);
int callout_drain(struct callout *);
void devctl_notify(const char *, const char *, const char *, const char *);
void TUNABLE_INT_FETCH(const char *, int *);
int snprintf(char *, size_t, const char *, ...)
    __attribute__((format(printf, 3, 4)));
/* eventhandler / watchdog */
typedef void *eventhandler_tag;
#define WD_INTERVAL 0xff
typedef void (*fake_wd_fn)(void *, u_int, int *);
#define watchdog_list 0
#define shutdown_final 1
#define SHUTDOWN_PRI_LAST 255
eventhandler_tag fake_eh_register(int, void *, void *);
void fake_eh_deregister(int, eventhandler_tag);
#define EVENTHANDLER_REGISTER(name, fn, arg, pri)                              \
	fake_eh_register(name, (void *)(fn), arg)
#define EVENTHANDLER_DEREGISTER(name, tag) fake_eh_deregister(name, tag)
#endif

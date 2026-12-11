#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tests/Makefile
# Created:   2026-12-05
#
# Copyright (C) 2026 Dmitriy Eliseev
# See the LICENSE file in the top-level directory.
#
# Host-side tests of the driver logic (no kernel needed).  Works with
# GNU make (Linux) and with make(1) on FreeBSD: "make -C tests test".

CC?=		cc
CFLAGS+=	-g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function \
		-Wno-unused-variable -I stubs -I .

drvtest: drvtest.c ../f71889f.c sim/sim_sio.h stubs/fakekern.h
	${CC} ${CFLAGS} -o drvtest drvtest.c

test: drvtest
	./drvtest

sanitize: drvtest.c ../f71889f.c
	${CC} ${CFLAGS} -fsanitize=address,undefined -o drvtest_asan drvtest.c
	./drvtest_asan

clean:
	rm -f drvtest drvtest_asan

.PHONY: test sanitize clean

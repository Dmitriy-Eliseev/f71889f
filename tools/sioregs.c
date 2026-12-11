/*-
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Program:   f71889f
 * File:      tools/sioregs.c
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
 * sioregs - read-only dump of the F71889F Super I/O configuration space.
 *
 * Does what superiotool does (enter config mode, select a logical device,
 * read registers, leave config mode) but dumps whole register ranges,
 * including the watchdog registers of LDN 07 that superiotool leaves out.
 * Nothing is written except the logical device selector (reg 0x07) and the
 * config-mode enter/exit keys.
 *
 * Needs root and /dev/io (securelevel -1). Do not run it while the f71889f
 * module is being loaded or the machine is suspending/resuming.
 *
 * Build: cc -O2 -o sioregs sioregs.c
 * Usage: sioregs [config_port]       (default 0x4e)
 */

#include <sys/types.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static unsigned int port = 0x4e;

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

static uint8_t
rd(uint8_t reg)
{
	out8(port, reg);
	return (in8(port + 1));
}

static void
select_ldn(uint8_t ldn)
{
	out8(port, 0x07);
	out8(port + 1, ldn);
}

/*
 * Writing 0xaa to the index port is the "leave config mode" key (and 0x87
 * the "enter" key), so those two indexes must never be used for a read.
 * They are shown as "xx".
 */
static int
index_is_key(unsigned int r)
{
	return (r == 0x87 || r == 0xaa);
}

static void
dump_range(uint8_t first, uint8_t last)
{
	unsigned int r;

	printf("      ");
	for (r = 0; r < 16; r++)
		printf(" %x ", r);
	printf("\n");
	for (r = first & 0xf0; r <= last; r++) {
		if ((r & 0xf) == 0)
			printf("%s%02x:   ", r == (unsigned)(first & 0xf0) ?
			    "" : "\n", r);
		if (r < first)
			printf(" ..");
		else if (index_is_key(r))
			printf(" xx");
		else
			printf(" %02x", rd((uint8_t)r));
	}
	printf("\n");
}

/* Still in config mode and still talking to the F71889F? */
static int
still_in_config_mode(void)
{
	return (rd(0x20) == 0x07 && rd(0x21) == 0x23);
}

int
main(int argc, char **argv)
{
	static const struct { uint8_t ldn; const char *name; } ldns[] = {
		{ 0x04, "Hardware monitor" },
		{ 0x06, "GPIO" },
		{ 0x07, "VID / watchdog" },
		{ 0x0a, "PME / ACPI" },
		{ 0x0b, "VREF" },
	};
	unsigned int i;
	uint8_t chip1, chip2, v1, v2, mf2, acpi3 = 0;

	if (argc > 1)
		port = (unsigned int)strtoul(argv[1], NULL, 0);
	if (open("/dev/io", O_RDWR) < 0) {
		perror("/dev/io");
		return (1);
	}

	out8(port, 0x87);
	out8(port, 0x87);
	chip1 = rd(0x20);
	chip2 = rd(0x21);
	v1 = rd(0x23);
	v2 = rd(0x24);
	if (chip1 != 0x07 || chip2 != 0x23 || v1 != 0x19 || v2 != 0x34) {
		out8(port, 0xaa);
		fprintf(stderr,
		    "no F71889F at 0x%x (chip %02x%02x, vendor %02x%02x)\n",
		    port, chip1, chip2, v1, v2);
		return (1);
	}

	printf("# F71889F Super I/O config space at 0x%x\n", port);
	printf("\n== Global registers 0x20-0x2f ==\n");
	dump_range(0x20, 0x2f);
	mf2 = rd(0x2b);

	for (i = 0; i < sizeof(ldns) / sizeof(ldns[0]); i++) {
		select_ldn(ldns[i].ldn);
		printf("\n== LDN 0x%02x (%s), registers 0x30-0xff ==\n",
		    ldns[i].ldn, ldns[i].name);
		dump_range(0x30, 0xff);
		if (!still_in_config_mode()) {
			fprintf(stderr, "lost config mode after LDN 0x%02x, "
			    "results after this point are invalid\n",
			    ldns[i].ldn);
			return (1);
		}
		if (ldns[i].ldn == 0x0a)
			acpi3 = rd(0xf6);
	}
	out8(port, 0xaa);

	/* Only things the datasheet spells out explicitly are decoded. */
	printf("\n== Decoded (datasheet V0.28P) ==\n");
	printf("reg 0x2b[5:4] GPIO12/WDTRST# pin function: %s\n",
	    ((mf2 >> 4) & 3) == 0 ? "WDTRST#" :
	    ((mf2 >> 4) & 3) == 3 ? "GPIO12" : "reserved");
	printf("LDN 0x0a reg 0xf6 bit5 WDT_RST_EN (WDT reset via PWROK): %d\n",
	    (acpi3 >> 5) & 1);
	return (0);
}

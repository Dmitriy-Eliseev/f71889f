#!/bin/sh
#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/collect.sh
# Created:   2026-12-05
#
# Copyright (C) 2026 Dmitriy Eliseev
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions
# are met:
# 1. Redistributions of source code must retain the above copyright
#    notice, this list of conditions and the following disclaimer.
# 2. Redistributions in binary form must reproduce the above copyright
#    notice, this list of conditions and the following disclaimer in the
#    documentation and/or other materials provided with the distribution.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
# A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
# HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
# LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
# DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
# THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
# (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
# OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#
# collect.sh - gather everything needed to review the f71889f driver into a
# single text file. Read-only: only sysctl reads and a few informational
# commands. Run as root with the f71889f module loaded.
#
# Usage: sh collect.sh
# Output: f71889f-report_<host>_<time>.txt in the current directory.

DIR=$(cd "$(dirname "$0")" && pwd)
OUT="f71889f-report_$(hostname -s)_$(date +%Y%m%d-%H%M%S).txt"

sec() {
	printf '\n===== %s =====\n' "$*"
}

run() {
	printf '$ %s\n' "$*"
	"$@" 2>&1
}

{
	echo "f71889f report, $(date '+%Y-%m-%d %H:%M:%S')"

	sec "system"
	run uname -a
	run freebsd-version -kru
	run sysctl hw.model hw.ncpu kern.securelevel

	sec "SMBIOS"
	kenv 2>/dev/null | grep '^smbios\.' || echo "(no smbios.* in kenv)"

	sec "modules"
	kldstat -v 2>&1 | grep -E 'f71889f|coretemp' || echo "(none loaded)"
	if [ -f /boot/loader.conf ]; then
		echo '$ grep -E "f71889f|coretemp" /boot/loader.conf'
		grep -E 'f71889f|coretemp' /boot/loader.conf || echo "(not in loader.conf)"
	fi

	sec "dmesg"
	dmesg 2>&1 | grep -i -E 'f71889f|coretemp|superio' || echo "(nothing)"

	sec "device tree"
	devinfo -v 2>/dev/null | grep -A4 f71889f || echo "(not found)"

	sec "sysctl dev.f71889f.0"
	run sysctl dev.f71889f.0

	sec "CPU temperatures (coretemp)"
	sysctl -a 2>/dev/null | grep -E '^dev\.cpu\.[0-9]+\.temperature' ||
	    echo "(coretemp not loaded)"

	sec "watchdog support in the kernel"
	sysctl -a 2>/dev/null | grep -i -E 'watchdog|wdog' || echo "(no watchdog sysctls)"
	ls /dev 2>/dev/null | grep -i -E 'watchdog|fido' || echo "(no watchdog device nodes)"
	if [ -x /usr/sbin/watchdogd ]; then
		echo "watchdogd is installed (not checked whether it runs)"
	fi

	sec "superiotool -d"
	if command -v superiotool >/dev/null 2>&1; then
		superiotool -d 2>&1
	else
		echo "(superiotool not installed)"
	fi

	sec "hardware monitor registers"
	sh "$DIR/regdump.sh" 2>&1
} > "$OUT"

echo "report written to $OUT"
echo "also run:  sh $DIR/sioregs.sh > sioregs.txt"

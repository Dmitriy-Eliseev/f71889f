#!/bin/sh
#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/regdump.sh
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
# regdump.sh - read-only dump of the F71889F hardware monitor registers
# 0x00-0xFF, read through the f71889f driver (reg_index / reg_value).
#
# Nothing is written to the chip; only the driver's reg_index selector is
# changed and put back afterwards. Reserved registers read as 0xff.
#
# Usage: sh regdump.sh > regdump.txt

D=dev.f71889f.0

if ! sysctl -n $D.reg_value >/dev/null 2>&1; then
	echo "f71889f driver is not loaded (kldload ./f71889f.ko)" >&2
	exit 1
fi

saved=$(sysctl -n $D.reg_index)

echo "# F71889F hardware monitor registers, $(date '+%Y-%m-%d %H:%M:%S')"
printf "      "
c=0
while [ $c -lt 16 ]; do
	printf " %x " $c
	c=$((c + 1))
done
echo

r=0
while [ $r -lt 256 ]; do
	if [ $((r % 16)) -eq 0 ]; then
		[ $r -ne 0 ] && echo
		printf "%02x:   " $r
	fi
	sysctl $D.reg_index=$r >/dev/null 2>&1
	v=$(sysctl -n $D.reg_value 2>/dev/null)
	if [ -n "$v" ]; then
		printf " %02x" "$v"
	else
		printf " --"
	fi
	r=$((r + 1))
done
echo

sysctl $D.reg_index="$saved" >/dev/null 2>&1

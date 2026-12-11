#!/bin/sh
#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/cputemp_test.sh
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
# cputemp_test.sh - which F71889F temperature sensor follows the CPU die?
#
# Samples the three F71889F sensors and every core's coretemp value once a
# second through three phases (idle, full load on all cores, cool-down),
# writes a CSV and prints a summary (see cputemp_summary.awk).
#
# Needs root (loads coretemp, starts CPU load). The f71889f module must be
# loaded. Takes idle+load+cool seconds (default 30+90+90 = 3.5 minutes).
#
# Usage: sh cputemp_test.sh [idle_s [load_s [cool_s]]]
# Output: cputemp_<host>_<time>.csv in the current directory.

D=dev.f71889f.0
IDLE=${1:-30}
LOAD=${2:-90}
COOL=${3:-90}
DIR=$(cd "$(dirname "$0")" && pwd)

if [ "$(id -u)" != 0 ]; then
	echo "run as root" >&2
	exit 1
fi
if ! sysctl -n $D.temp0 >/dev/null 2>&1; then
	echo "f71889f driver is not loaded (kldload ./f71889f.ko)" >&2
	exit 1
fi
if ! sysctl -n dev.cpu.0.temperature >/dev/null 2>&1; then
	kldload coretemp 2>/dev/null
	if ! sysctl -n dev.cpu.0.temperature >/dev/null 2>&1; then
		echo "coretemp is not available" >&2
		exit 1
	fi
fi

NCPU=$(sysctl -n hw.ncpu)
CSV="cputemp_$(hostname -s)_$(date +%Y%m%d-%H%M%S).csv"
PIDS=""

stop_load() {
	if [ -n "$PIDS" ]; then
		kill $PIDS 2>/dev/null
		PIDS=""
	fi
}
trap 'stop_load' EXIT
trap 'stop_load; exit 130' INT TERM

# Print a sysctl value without the trailing "C"; empty if the read fails.
val() {
	sysctl -n "$1" 2>/dev/null | tr -d 'C'
}

header="t,phase,temp0,temp1,temp2"
c=0
while [ $c -lt "$NCPU" ]; do
	header="$header,core$c"
	c=$((c + 1))
done
echo "$header" > "$CSV"

T0=$(date +%s)

# run_phase <name> <seconds>
run_phase() {
	phase=$1
	end=$(( $(date +%s) + $2 ))
	while [ "$(date +%s)" -lt "$end" ]; do
		t=$(( $(date +%s) - T0 ))
		line="$t,$phase,$(val $D.temp0),$(val $D.temp1),$(val $D.temp2)"
		c=0
		while [ $c -lt "$NCPU" ]; do
			line="$line,$(val dev.cpu.$c.temperature)"
			c=$((c + 1))
		done
		echo "$line" >> "$CSV"
		sleep 1
	done
}

echo "idle ${IDLE}s ..."
run_phase idle "$IDLE"

echo "load on $NCPU cores for ${LOAD}s ..."
c=0
while [ $c -lt "$NCPU" ]; do
	yes > /dev/null &
	PIDS="$PIDS $!"
	c=$((c + 1))
done
run_phase load "$LOAD"
stop_load

echo "cool-down ${COOL}s ..."
run_phase cool "$COOL"

echo
echo "samples written to $CSV"
echo
awk -f "$DIR/cputemp_summary.awk" "$CSV"

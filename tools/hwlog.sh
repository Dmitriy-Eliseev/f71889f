#!/bin/sh
#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/hwlog.sh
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
# hwlog.sh - long-running log of all f71889f values, for a stability check.
# Looks for read errors (empty fields), outliers and sudden jumps, which
# would point at a race on the shared I/O ports or a flaky sensor.
#
# Usage: sh hwlog.sh [interval_s [duration_s]]     (defaults: 5 s, 1 hour)
#        nohup sh hwlog.sh 5 21600 &                (6 hours in the background)
# Output: hwlog_<host>_<time>.csv; the summary is printed at the end and can
#         be repeated with:  awk -f hwsummary.awk hwlog_*.csv

D=dev.f71889f.0
INTERVAL=${1:-5}
DURATION=${2:-3600}
DIR=$(cd "$(dirname "$0")" && pwd)

if ! sysctl -n $D.temp0 >/dev/null 2>&1; then
	echo "f71889f driver is not loaded (kldload ./f71889f.ko)" >&2
	exit 1
fi
if ! sysctl -n dev.cpu.0.temperature >/dev/null 2>&1; then
	kldload coretemp 2>/dev/null
fi

NCPU=$(sysctl -n hw.ncpu)
CSV="hwlog_$(hostname -s)_$(date +%Y%m%d-%H%M%S).csv"

# Value of a sysctl without a trailing "C"; empty if the read fails.
val() {
	sysctl -n "$1" 2>/dev/null | tr -d 'C'
}

header="time,temp0,temp1,temp2,fan0,fan1,fan2"
i=0
while [ $i -lt 9 ]; do
	header="$header,in$i"
	i=$((i + 1))
done
header="$header,core_max"
echo "$header" > "$CSV"
echo "logging to $CSV every ${INTERVAL}s for ${DURATION}s"

end=$(( $(date +%s) + DURATION ))
while [ "$(date +%s)" -lt "$end" ]; do
	line="$(date +%Y-%m-%dT%H:%M:%S)"
	for n in temp0 temp1 temp2 fan0 fan1 fan2 in0 in1 in2 in3 in4 in5 in6 in7 in8; do
		line="$line,$(val $D.$n)"
	done
	max=""
	c=0
	while [ $c -lt "$NCPU" ]; do
		v=$(val dev.cpu.$c.temperature)
		if [ -n "$v" ]; then
			if [ -z "$max" ] || [ "${v%.*}" -gt "${max%.*}" ]; then
				max=$v
			fi
		fi
		c=$((c + 1))
	done
	echo "$line,$max" >> "$CSV"
	sleep "$INTERVAL"
done

echo
awk -f "$DIR/hwsummary.awk" "$CSV"

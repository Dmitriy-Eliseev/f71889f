# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/hwsummary.awk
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

# hwsummary.awk - summary of an hwlog.sh CSV.
#
# Usage: awk -f hwsummary.awk hwlog_*.csv
#
# Per column: number of samples, number of empty (failed) reads, min, max,
# mean, and the number of "jumps" between consecutive samples larger than a
# threshold (temperatures 8 C, fans 600 RPM, voltages 400 mV), with the time
# of the first jump. Isolated jumps in an otherwise smooth series are the
# signature of a glitchy read.

BEGIN { FS = "," }
NR == 1 {
	ncol = NF
	for (c = 2; c <= NF; c++) {
		name[c] = $c
		if (name[c] ~ /^(temp|core)/)
			thr[c] = 8
		else if (name[c] ~ /^fan/)
			thr[c] = 600
		else
			thr[c] = 400
	}
	next
}
{
	rows++
	if (rows == 1)
		first = $1
	last = $1
	for (c = 2; c <= ncol; c++) {
		if ($c == "") {
			empty[c]++
			continue
		}
		v = $c + 0
		cnt[c]++
		sum[c] += v
		if (!(c in mn) || v < mn[c]) mn[c] = v
		if (!(c in mx) || v > mx[c]) mx[c] = v
		if (c in prev) {
			d = v - prev[c]
			if (d < 0) d = -d
			if (d > thr[c]) {
				jumps[c]++
				if (!(c in jt)) jt[c] = $1
			}
		}
		prev[c] = v
	}
}
END {
	if (rows == 0) {
		print "no samples"
		exit 1
	}
	printf "%d samples, %s .. %s\n\n", rows, first, last
	printf "%-9s %7s %6s %8s %8s %9s %7s  %s\n",
	    "column", "samples", "empty", "min", "max", "mean", "jumps", "first jump"
	for (c = 2; c <= ncol; c++)
		printf "%-9s %7d %6d %8s %8s %9s %7d  %s\n", name[c],
		    cnt[c], empty[c],
		    (c in mn) ? sprintf("%.1f", mn[c]) : "NA",
		    (c in mx) ? sprintf("%.1f", mx[c]) : "NA",
		    cnt[c] ? sprintf("%.1f", sum[c] / cnt[c]) : "NA",
		    jumps[c], (c in jt) ? jt[c] : "-"
}

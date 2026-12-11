# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/cputemp_summary.awk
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

# cputemp_summary.awk - summary of a cputemp_test.sh CSV.
#
# Usage: awk -f cputemp_summary.awk cputemp_*.csv
#
# One row for each F71889F sensor, each core and the mean of the cores:
#   idle      mean of the last 10 idle samples
#   peak      highest value during the load phase
#   rise      peak - idle
#   +3s ...   gain over idle 3, 10 and 30 s after the load started
#   up50/90   seconds after load start until 50% / 90% of the rise is reached
#   down50    seconds after load end until half of the drop is reached
#   r         Pearson correlation with the mean of the cores over
#             load + cool-down
# A sensor close to the die reacts within a few seconds; one on the board
# or the heatsink lags. Values are whole degrees, so timings are +-1 s.
# A rise or drop below 3 degrees shows NA in the timing columns.

function mean_last(s, ph, n,    i, sum, cnt) {
	sum = 0; cnt = 0
	for (i = nrow; i >= 1 && cnt < n; i--)
		if (P[i] == ph && S[s, i] != "") {
			sum += S[s, i]
			cnt++
		}
	return cnt ? sum / cnt : ""
}

# gain of sensor s over base, using the last sample taken within sec
# seconds after the load started
function gain_at(s, base, sec,    i, v) {
	v = ""
	for (i = 1; i <= nrow; i++)
		if (P[i] == "load" && T[i] - L0 <= sec && S[s, i] != "")
			v = S[s, i]
	return (v == "" || base == "") ? "NA" : sprintf("%.0f", v - base)
}

function fmt(x, w) {
	return (x == "") ? sprintf("%" w "s", "NA") : sprintf("%" w ".1f", x)
}

BEGIN { FS = ","; nrow = 0 }
NR == 1 {
	nc = NF - 5
	next
}
{
	nrow++
	T[nrow] = $1
	P[nrow] = $2
	for (s = 1; s <= 3 + nc; s++)
		S[s, nrow] = $(s + 2)
	# mean of the cores (the reference series)
	sum = 0; cnt = 0
	for (c = 4; c <= 3 + nc; c++)
		if (S[c, nrow] != "") {
			sum += S[c, nrow]
			cnt++
		}
	S[4 + nc, nrow] = cnt ? sum / cnt : ""
}
END {
	if (nrow == 0) {
		print "no samples"
		exit 1
	}
	ns = 4 + nc
	NAME[1] = "temp0 (T1)"
	NAME[2] = "temp1 (T2)"
	NAME[3] = "temp2 (T3)"
	for (c = 0; c < nc; c++)
		NAME[4 + c] = "core" c
	NAME[ns] = "cores (mean)"

	for (i = 1; i <= nrow; i++) {
		if (P[i] == "load" && L0 == "") L0 = T[i]
		if (P[i] == "cool" && C0 == "") C0 = T[i]
	}

	printf "%-13s %6s %6s %6s %4s %4s %4s %8s %8s %9s %6s\n", "sensor",
	    "idle", "peak", "rise", "+3s", "+10s", "+30s", "up50(s)",
	    "up90(s)", "down50(s)", "r"

	for (s = 1; s <= ns; s++) {
		base = mean_last(s, "idle", 10)
		cend = mean_last(s, "cool", 10)
		peak = ""
		for (i = 1; i <= nrow; i++)
			if (P[i] == "load" && S[s, i] != "" &&
			    (peak == "" || S[s, i] + 0 > peak + 0))
				peak = S[s, i]

		up50 = up90 = dn50 = "NA"
		rise = (base != "" && peak != "") ? peak - base : ""
		if (rise != "" && rise >= 3) {
			for (i = 1; i <= nrow; i++) {
				if (P[i] != "load" || S[s, i] == "")
					continue
				if (up50 == "NA" && S[s, i] >= base + 0.5 * rise)
					up50 = T[i] - L0
				if (up90 == "NA" && S[s, i] >= base + 0.9 * rise)
					up90 = T[i] - L0
			}
		}
		drop = (cend != "" && peak != "") ? peak - cend : ""
		if (drop != "" && drop >= 3) {
			for (i = 1; i <= nrow; i++) {
				if (P[i] != "cool" || S[s, i] == "")
					continue
				if (S[s, i] <= peak - 0.5 * drop) {
					dn50 = T[i] - C0
					break
				}
			}
		}

		n = sx = sy = sxx = syy = sxy = 0
		for (i = 1; i <= nrow; i++) {
			if (P[i] == "idle" || S[s, i] == "" || S[ns, i] == "")
				continue
			x = S[s, i] + 0
			y = S[ns, i] + 0
			n++; sx += x; sy += y
			sxx += x * x; syy += y * y; sxy += x * y
		}
		r = "NA"
		den = (n * sxx - sx * sx) * (n * syy - sy * sy)
		if (n > 2 && den > 0)
			r = (n * sxy - sx * sy) / sqrt(den)

		printf "%-13s %s %s %s %4s %4s %4s %8s %8s %9s %6s\n", NAME[s],
		    fmt(base, 6), fmt(peak, 6), fmt(rise, 6),
		    gain_at(s, base, 3), gain_at(s, base, 10),
		    gain_at(s, base, 30), up50, up90, dn50,
		    (r == "NA") ? "NA" : sprintf("%.3f", r)
	}
}

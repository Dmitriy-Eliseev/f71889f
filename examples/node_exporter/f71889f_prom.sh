#!/bin/sh
#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      examples/node_exporter/f71889f_prom.sh
# Created:   2026-12-10
#
# Copyright (C) 2026 Dmitriy Eliseev
# See the LICENSE file in the top-level directory.
#
# Exports the f71889f sensors for the node_exporter textfile collector.
#
# usage: f71889f_prom.sh [-d dir] [-i seconds] [-c count]
#
#   -d dir      textfile collector directory (default /var/tmp/node_exporter)
#   -c count    number of samples per run (default 1)
#   -i seconds  pause between the samples (default 10)
#
# From cron, once a minute, with a sample every 10 seconds:
#   * * * * * root /usr/local/bin/f71889f_prom.sh -c 6 -i 10
#
# Sensor names come from the board profile (sysctl -d), inputs whose role is
# unknown are not exported.  Limits that are switched off are not exported.

usage()
{
	echo "usage: ${0##*/} [-d dir] [-i seconds] [-c count]" >&2
	exit 2
}

DIR=/var/tmp/node_exporter
INTERVAL=10
COUNT=1
SYSCTL=${SYSCTL:-sysctl}		# overridable for testing

while getopts d:i:c: o; do
	case $o in
	d) DIR=$OPTARG ;;
	i) INTERVAL=$OPTARG ;;
	c) COUNT=$OPTARG ;;
	*) usage ;;
	esac
done
case $INTERVAL in ''|*[!0-9]*) usage ;; esac
case $COUNT in ''|*[!0-9]*|0) usage ;; esac

mkdir -p "$DIR" || exit 1
DESC=$(mktemp /tmp/f71889f_desc.XXXXXX) || exit 1
VALS=$(mktemp /tmp/f71889f_vals.XXXXXX) || exit 1
OUT=
trap 'rm -f "$DESC" "$VALS" "$OUT"' EXIT HUP INT TERM

# The descriptions do not change while the module is loaded.
$SYSCTL -d dev.f71889f.0 > "$DESC" 2>/dev/null

collect()
{
	OUT=$(mktemp "$DIR/.f71889f.XXXXXX") || return 1
	up=0
	if $SYSCTL dev.f71889f.0 > "$VALS" 2>/dev/null && [ -s "$VALS" ]; then
		up=1
	fi
	awk -v up=$up '
	function num(v) { sub(/C$/, "", v); return v + 0 }
	function text(line) { return substr(line, index(line, ": ") + 2) }
	function key(line,   k) {
		k = line
		sub(/: .*/, "", k)
		sub(/^dev\.f71889f\.0\./, "", k)
		return k
	}
	function label(k,   d) {
		d = desc[k]
		sub(/ \((mV|RPM)(, [a-z ]+)?\)$/, "", d)
		gsub(/\\/, "\\\\", d)
		gsub(/"/, "\\\"", d)
		return d
	}
	function put(m, n, val, named, k) {
		val_[m, n] = val
		lab_[m, n] = "sensor=\"" k "\""
		if (named && label(k) != "")
			lab_[m, n] = lab_[m, n] ",name=\"" label(k) "\""
	}
	BEGIN {
		nm = 0
		def("f71889f_temperature_celsius", "Temperature.")
		def("f71889f_temperature_warn_celsius", "Warning threshold.")
		def("f71889f_temperature_crit_celsius", "Critical threshold.")
		def("f71889f_voltage_volts", "Voltage after the board multiplier.")
		def("f71889f_voltage_min_volts", "Lower voltage limit.")
		def("f71889f_voltage_max_volts", "Upper voltage limit.")
		def("f71889f_fan_rpm", "Fan speed, 0 = stopped or not connected.")
		def("f71889f_fan_min_rpm", "Fan alarm limit.")
		def("f71889f_fan_required", "1 if the fan must always run.")
	}
	function def(m, h) { mn[nm] = m; mh[nm] = h; nm++ }
	FNR == NR { desc[key($0)] = text($0); next }
	{
		k = key($0); v = text($0)
		if (k ~ /^temp[0-9]$/)
			put("f71889f_temperature_celsius", substr(k, 5, 1), num(v), 1, k)
		else if (k ~ /^temp[0-9]_warn$/ && num(v) > -200)
			put("f71889f_temperature_warn_celsius", substr(k, 5, 1), num(v), 0, substr(k, 1, 5))
		else if (k ~ /^temp[0-9]_crit$/ && num(v) > -200)
			put("f71889f_temperature_crit_celsius", substr(k, 5, 1), num(v), 0, substr(k, 1, 5))
		else if (k ~ /^in[0-9]$/ && desc[k] !~ /role unknown/)
			put("f71889f_voltage_volts", substr(k, 3, 1), v / 1000, 1, k)
		else if (k ~ /^in[0-9]_min$/ && v > 0 && desc[substr(k, 1, 3)] !~ /role unknown/)
			put("f71889f_voltage_min_volts", substr(k, 3, 1), v / 1000, 0, substr(k, 1, 3))
		else if (k ~ /^in[0-9]_max$/ && v > 0 && desc[substr(k, 1, 3)] !~ /role unknown/)
			put("f71889f_voltage_max_volts", substr(k, 3, 1), v / 1000, 0, substr(k, 1, 3))
		else if (k ~ /^fan[0-9]$/)
			put("f71889f_fan_rpm", substr(k, 4, 1), v + 0, 1, k)
		else if (k ~ /^fan[0-9]_min$/ && v > 0)
			put("f71889f_fan_min_rpm", substr(k, 4, 1), v + 0, 0, substr(k, 1, 4))
		else if (k ~ /^fan[0-9]_required$/)
			put("f71889f_fan_required", substr(k, 4, 1), v + 0, 0, substr(k, 1, 4))
		else if (k == "wdt_active")
			wdt = v + 0
	}
	END {
		print "# HELP f71889f_up 1 if the f71889f driver answered."
		print "# TYPE f71889f_up gauge"
		print "f71889f_up " up
		if (!up)
			exit
		print "# HELP f71889f_watchdog_active 1 while the watchdog timer runs."
		print "# TYPE f71889f_watchdog_active gauge"
		print "f71889f_watchdog_active " wdt
		for (i = 0; i < nm; i++) {
			first = 1
			for (n = 0; n < 10; n++) {
				if (!((mn[i], n) in val_))
					continue
				if (first) {
					printf "# HELP %s %s\n# TYPE %s gauge\n", mn[i], mh[i], mn[i]
					first = 0
				}
				printf "%s{%s} %s\n", mn[i], lab_[mn[i], n], val_[mn[i], n]
			}
		}
	}' "$DESC" "$VALS" > "$OUT" || return 1
	chmod 644 "$OUT"
	mv "$OUT" "$DIR/f71889f.prom" || return 1
	OUT=
}

n=0
while [ $n -lt $COUNT ]; do
	collect || exit 1
	n=$((n + 1))
	[ $n -lt $COUNT ] && sleep $INTERVAL
done
exit 0

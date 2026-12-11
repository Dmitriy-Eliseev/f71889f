#!/bin/sh
#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/wdttest.sh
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
# wdttest.sh - one-shot experiment: does the F71889F watchdog reset this
# machine? Builds and runs wdttest.c (see the comment at its top).
#
# WARNING: if the watchdog output works, the machine is reset hard, without
# a clean shutdown. Stop anything important and let the disks settle first.
#
# Usage: sh wdttest.sh <pin|pwrok|both> [timeout_s]     (default 20 s)
#   Try "pin" first. If it ends with "chip timed out but the machine did not
#   reset", try "pwrok".
# Output: wdttest_<mode>_<time>.log (written with fsync; after a reset it
#         holds everything up to the last second before it).

MODE=$1
TIMEOUT=${2:-20}
DIR=$(cd "$(dirname "$0")" && pwd)

case "$MODE" in
pin|pwrok|both|clear) ;;
*)
	echo "usage: sh wdttest.sh <pin|pwrok|both> [timeout_s]" >&2
	exit 1
	;;
esac

if [ "$(id -u)" != 0 ]; then
	echo "run as root" >&2
	exit 1
fi
if [ ! -c /dev/io ]; then
	echo "/dev/io is not available (kern.securelevel must be -1)" >&2
	exit 1
fi
if ! command -v cc >/dev/null 2>&1; then
	echo "cc not found" >&2
	exit 1
fi

if [ "$MODE" = clear ]; then
	cc -O2 -o /tmp/wdtclear.$$ "$DIR/wdttest.c" || exit 1
	/tmp/wdtclear.$$ clear --i-understand; rc=$?
	rm -f /tmp/wdtclear.$$
	exit $rc
fi

cat <<EOF
This arms the F71889F watchdog (mode: $MODE) for $TIMEOUT seconds without
keeping it alive. If the board connects its output to the reset logic, this
machine will RESET HARD in about $TIMEOUT seconds, with no clean shutdown.

 - stop anything that must not be interrupted
 - after the reset check the disks as usual (fsck / zpool status)
 - Ctrl-C during the countdown disarms the watchdog and restores the chip

EOF
printf 'Type YES (capital letters) to continue: '
read ANS
if [ "$ANS" != YES ]; then
	echo "aborted"
	exit 1
fi

BIN=$(mktemp /tmp/wdttest.XXXXXX) || exit 1
trap 'rm -f "$BIN"' EXIT
cc -O2 -o "$BIN" "$DIR/wdttest.c" || exit 1

LOG="wdttest_${MODE}_$(date +%Y%m%d-%H%M%S).log"
sync
sleep 2
"$BIN" "$MODE" "$TIMEOUT" --i-understand --log "$LOG"

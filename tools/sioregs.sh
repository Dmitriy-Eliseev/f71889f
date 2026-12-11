#!/bin/sh
#
# SPDX-License-Identifier: BSD-2-Clause
#
# Program:   f71889f
# File:      tools/sioregs.sh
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
# sioregs.sh - build and run sioregs.c, a read-only dump of the F71889F
# Super I/O configuration space (global registers and LDN 04/06/07/0A/0B).
#
# Needs root, a C compiler (cc is part of the FreeBSD base system) and
# /dev/io, which only works at kern.securelevel -1 (the default).
#
# Usage: sh sioregs.sh > sioregs.txt

DIR=$(cd "$(dirname "$0")" && pwd)

if [ "$(id -u)" != 0 ]; then
	echo "run as root" >&2
	exit 1
fi
if [ ! -c /dev/io ]; then
	echo "/dev/io is not available" >&2
	exit 1
fi
if ! command -v cc >/dev/null 2>&1; then
	echo "cc not found" >&2
	exit 1
fi

BIN=$(mktemp /tmp/sioregs.XXXXXX) || exit 1
trap 'rm -f "$BIN"' EXIT

cc -O2 -o "$BIN" "$DIR/sioregs.c" || exit 1
"$BIN" "$@"

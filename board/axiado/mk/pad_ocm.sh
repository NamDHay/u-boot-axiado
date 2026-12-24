#!/bin/sh
# SPDX-License-Identifier: GPL-2.0+
#
# Prepend 8 KiB of zeros to an mK U-Boot linked at 0x80202000 (the CPU reset
# address), so the result loads at the OCM base 0x80200000.
#
# usage: board/axiado/mk/pad_ocm.sh [in.bin [out.bin]]
#        default: u-boot.bin -> u-boot-ocm.bin
set -eu

PAD=8192
LINK=0000000080202000

in=${1:-u-boot.bin}
out=${2:-u-boot-ocm.bin}

die() { echo "$0: $*" >&2; exit 1; }

# start.S stores CONFIG_TEXT_BASE 8 bytes into the image
text_base() { od -An -tx8 -j"$1" -N8 "$in" 2>/dev/null | tr -d ' '; }

[ -f "$in" ] || die "$in: no such file"
[ "$(realpath "$in")" != "$(realpath -m "$out")" ] || die "input and output are the same file"

if [ "$(text_base 8)" = "$LINK" ]; then
	{ head -c "$PAD" /dev/zero; cat "$in"; } > "$out"
	echo "$out: added $PAD bytes, load at 0x80200000, entry 0x80202000"
elif [ "$(text_base $((PAD + 8)))" = "$LINK" ]; then
	cp "$in" "$out"
	echo "$out: $in already has the $PAD byte header, copied as is"
else
	die "$in is not a U-Boot image linked at 0x80202000"
fi

#!/usr/bin/env bash
#
# Copyright (c) 2026 Axiado Corporation
#
# SPDX-License-Identifier: Apache-2.0
#
# Stage a Zephyr image into a b0 ZeBu test directory, in place of the
# bare-metal CPUX0_C0 image.
#
#   mk_zebu_image.sh <zephyr.bin> <test dir>
#
# Run after ./run -c has created the test directory and before emurun.sh.
# Regenerates every artifact the flow derives from the image:
#
#   cpux0_c0.bin            zero-padded to 8 bytes
#   cpux0_c0.hex            via append.sh, as the CPUX0_C0 Makefile does
#   cpux0_c0.ehex / .ebin   same
#   cpux0_preload.sim       xxd -ps -c 64 through little_endian.py
#   ocm_wrapper_*_sram_*    mk_ocm_split.py, which must sit alongside
#
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SPLIT="$HERE/mk_ocm_split.py"

# Byte offset of the image within OCM.
#
# The A35 does not start at the OCM base. block_en() in test_lib's
# svm_config.mk.c writes (KW_MEM_BASE_ADRS_SRAM + 0x2000) >> 2 to the CPU
# reset-vector register before releasing the core, so execution begins at
# 0x80202000. The image has to sit there, and must be linked for it.
OCM_OFFSET="${OCM_OFFSET:-0x2000}"

die() { printf '\nERROR: %s\n\n' "$*" >&2; exit 1; }

[ $# -eq 2 ] || die "usage: $(basename "$0") <zephyr.bin> <test dir>"

ZBIN=$(readlink -f "$1")
TESTDIR=$(readlink -f "$2")
CPUDIR="$TESTDIR/cpus/CPUX0_C0"

[ -f "$ZBIN" ]     || die "no such file: $ZBIN"
[ -d "$CPUDIR" ]   || die "$TESTDIR does not look like a test dir (no cpus/CPUX0_C0)"
[ -x "$CPUDIR/append.sh" ] || die "no append.sh in $CPUDIR"
[ -n "${W_ROOT:-}" ] || die "W_ROOT is not set -- source source_me.csh first"
[ -f "$W_ROOT/scripts/little_endian.py" ] || die "no little_endian.py under $W_ROOT/scripts"

[ -f "$SPLIT" ] || die "mk_ocm_split.py is not next to this script ($HERE)"

printf '== staging %s (%s bytes)\n' "$ZBIN" "$(stat -c%s "$ZBIN")"

# The image, zero-padded to an 8-byte boundary.
#
# Two separate requirements, and the larger one wins. Convert8to32.py
# rejects a length that is not a whole number of 32-bit words, and
# FormatOCMSRAM.py then pairs those into the OCM's 64-bit words and
# rejects an odd count ("Input file must contain even number of 32-bit
# words"). Padding to 8 satisfies both.
#
# Zero is safe to append: it lands past the end of the image, in memory
# Zephyr treats as .bss and zeroes at startup anyway.
cp -f "$ZBIN" "$CPUDIR/cpux0_c0.bin"
SIZE=$(stat -c%s "$CPUDIR/cpux0_c0.bin")
PAD=$(( (8 - (SIZE % 8)) % 8 ))
if [ "$PAD" -ne 0 ]; then
	printf '   padding %d byte(s) to an 8-byte boundary\n' "$PAD"
	head -c "$PAD" /dev/zero >> "$CPUDIR/cpux0_c0.bin"
fi

# Byte-per-line hex, plus the length-prefixed .ehex/.ebin. This is the same
# append.sh the CPUX0_C0 Makefile calls, so the formats match exactly.
# cpux0_c0.hex in the test dir is a symlink to the file this writes, so it
# follows along with no extra step.
printf '== append.sh\n'
( cd "$CPUDIR" && ./append.sh cpux0_c0.bin )

# 64-byte lines, byte-swapped per line. CPUX0_C0/Makefile writes this two
# directories up, which is the test dir.
printf '== cpux0_preload.sim\n'
( cd "$CPUDIR" \
  && xxd -ps -c 64 cpux0_c0.bin > temp.hex \
  && python3 "$W_ROOT/scripts/little_endian.py" temp.hex > "$TESTDIR/cpux0_preload.sim" )

# OCM bank images, split the way ocm_sram.sv actually decodes them.
#
# Not FormatOCMSRAM.py: that divides on byte address [3:2] into
# ocm_wrapper_N_sram_{0,1}_{0..3}, but the design has four banks of two
# halves and loads ocm_wrapper_N_sram_{0..3}_{0,1}. Half of what it writes
# goes to files nothing reads, and the banks that are read keep the
# previous test's contents.
printf '== OCM bank images\n'
python3 "$SPLIT" "$CPUDIR/cpux0_c0.bin" -o "$TESTDIR" -b "$OCM_OFFSET"

cat <<EOF

Staged into $TESTDIR

  cpux0_c0.bin       $(stat -c%s "$CPUDIR/cpux0_c0.bin") bytes
  cpux0_c0.hex       $(stat -c%s "$CPUDIR/cpux0_c0.hex") bytes
  cpux0_preload.sim  $(stat -c%s "$TESTDIR/cpux0_preload.sim") bytes
  ocm_wrapper_*.hex  $(ls "$TESTDIR"/ocm_wrapper_*.hex 2>/dev/null | wc -l) files, $(find "$TESTDIR" -maxdepth 1 -name 'ocm_wrapper_*.hex' -size +0 | wc -l) non-empty

Now run it:

    cd $TESTDIR
    /ax_fpga/zebu/scripts/emurun.sh zebuep1 \`realpath .\`

EOF


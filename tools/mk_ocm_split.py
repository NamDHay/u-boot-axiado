#!/usr/bin/env python3
#
# Copyright (c) 2026 Axiado Corporation
#
# SPDX-License-Identifier: Apache-2.0
#
# Split a raw binary into MK's OCM bank preload files.
#
#   mk_ocm_split.py <image.bin> [-o OUTDIR] [-b BASE]
#
# Layout from rtl/mk/kw_ocm_top/src/ocm_sram.sv, where bank_sel is
# ocm_addr[15:14] and each bank is a pair of 36-bit SRAMs:
#
#   u_sram_X_0:  {ecc[3:0], data[31:0]}
#   u_sram_X_1:  {ecc[7:4], data[63:32]}
#
# ocm_addr counts 64-bit words, so against a byte address:
#
#   wrapper = byte[20:19]     4 x 512 KiB = 2 MiB of OCM
#   bank    = byte[18:17]     4 banks of 128 KiB per wrapper
#   row     = byte[16:3]      16384 entries, the SRAM depth
#   half    = byte[2]         0 = data[31:0], 1 = data[63:32]
#
# Line N of a file is row N of that SRAM: memory -load is positional, so an
# image that does not start at row 0 needs its leading rows present as zeros.
# That is what --base is for.
#
# ECC is computed rather than zeroed; all 32 files are written so a previous
# image cannot survive in a bank this one does not reach.

import argparse
import pathlib
import struct
import sys

WRAPPERS = 4
BANKS = 4
HALVES = 2
ROWS = 1 << 14          # SRAM depth, ocm_addr[13:0]
BANK_BYTES = ROWS * 8   # 128 KiB


def _parity64(x: int) -> int:
    p = 0
    while x:
        p ^= x & 1
        x >>= 1
    return p


# Check-bit masks, from FormatOCMSRAM.py's translation of the RTL. The
# trailing 0/1 is the even/odd polarity each bit is generated with.
_CB = (
    (0b1011010011010001101101001101000101001011001011100100101100101110, 0),
    (0b0001010101010111000101010101011100010101010101110001010101010111, 0),
    (0b1010011010011001101001101001100110100110100110011010011010011001, 1),
    (0b0011100011100011001110001110001100111000111000110011100011100011, 1),
    (0b1100000011111100110000001111110011000000111111001100000011111100, 0),
    (0b1111111100000000111111110000000011111111000000001111111100000000, 0),
    (0b1111111100000000000000001111111111111111000000000000000011111111, 0),
    (0b0000000011111111111111110000000011111111000000000000000011111111, 0),
)


def ecc64(data: int) -> int:
    """8 ECC bits over one 64-bit OCM word."""
    ecc = 0
    for bit, (mask, polarity) in enumerate(_CB):
        ecc |= (_parity64(data & mask) ^ polarity) << bit
    return ecc


def main() -> int:
    ap = argparse.ArgumentParser(description="Split a binary into MK OCM bank files.")
    ap.add_argument("image", type=pathlib.Path, help="raw binary to split")
    ap.add_argument("-o", "--outdir", type=pathlib.Path, default=pathlib.Path("."),
                    help="where to write the .hex files (default: .)")
    ap.add_argument("-b", "--base", type=lambda s: int(s, 0), default=0,
                    help="byte offset of the image within OCM (default: 0)")
    args = ap.parse_args()

    data = args.image.read_bytes()

    if args.base % 8:
        sys.exit(f"base 0x{args.base:x} is not 8-byte aligned")

    pad = (-len(data)) % 8
    if pad:
        # A partial 64-bit word cannot be placed: the two halves are written
        # to different SRAMs, and a missing high half would leave whatever
        # was in that row before.
        data += b"\x00" * pad

    total = args.base + len(data)
    if total > WRAPPERS * BANKS * BANK_BYTES:
        sys.exit(f"image ends at 0x{total:x}, past the 2 MiB of OCM")

    # Row-indexed, not append-ordered: a word's line number in the file is
    # its row in the SRAM.
    banks = {(w, b, h): {} for w in range(WRAPPERS)
             for b in range(BANKS) for h in range(HALVES)}

    # ECC covers the whole 64-bit word, so walk them in pairs: the low half
    # carries ecc[3:0] with data[31:0], the high half ecc[7:4] with
    # data[63:32].
    words = [w for (w,) in struct.iter_unpack("<I", data)]

    for i in range(0, len(words), 2):
        lo, hi = words[i], words[i + 1]
        ecc = ecc64((hi << 32) | lo)

        for half, (word, nibble) in enumerate(((lo, ecc & 0xF), (hi, ecc >> 4))):
            byte = args.base + (i + half) * 4
            key = ((byte >> 19) & 3, (byte >> 17) & 3, half)
            banks[key][(byte >> 3) & (ROWS - 1)] = (nibble << 32) | word

    args.outdir.mkdir(parents=True, exist_ok=True)
    written = 0
    for (w, b, h), rows in sorted(banks.items()):
        path = args.outdir / f"ocm_wrapper_{w}_sram_{b}_{h}.hex"
        if rows:
            last = max(rows)
            # A gap row is real zero data, so its ECC is ecc64(0), not zero.
            blank_lo = (ecc64(0) & 0xF) << 32
            blank_hi = (ecc64(0) >> 4) << 32
            blank = blank_hi if h else blank_lo
            body = "".join(f"{rows.get(r, blank):09X}\n" for r in range(last + 1))
            written += 1
            print(f"  {path.name}  {len(rows)} words, rows "
                  f"0x{min(rows):x}-0x{last:x} ({last + 1} lines)")
        else:
            body = ""
        path.write_text(body)

    print(f"{len(data)} bytes ({len(data) // 4} words) into {written} of "
          f"{len(banks)} bank files; the rest emptied")
    return 0


if __name__ == "__main__":
    sys.exit(main())


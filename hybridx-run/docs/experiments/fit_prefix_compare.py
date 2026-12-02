#!/usr/bin/env python3
"""Compare the live (unfinished) .fit a run had when it was parked with the .fit its replay wrote.

The live file's header and trailer are not final, so the data bytes from offset 14 up to the live file's
last whole flush are compared. A faithful replay writes the same bytes. Prints the first difference and
which message it falls in, if any.

Usage:  python3 fit_prefix_compare.py <live.fit> <replayed.fit>
"""
import sys


def main(live, replayed):
    a = open(live, "rb").read()
    b = open(replayed, "rb").read()
    n = min(len(a), len(b))
    print(f"  live {len(a)} bytes, replayed {len(b)} bytes; comparing data bytes 14..{n}")
    for i in range(14, n):
        if a[i] != b[i]:
            print(f"  FIRST DIFFERENCE at byte {i} ({i - 14} into the data): live {a[i]:#04x}, replayed {b[i]:#04x}")
            print("   live    :", a[max(14, i - 12):i + 12].hex(" "))
            print("   replayed:", b[max(14, i - 12):i + 12].hex(" "))
            return 1
    print(f"  IDENTICAL for the first {n - 14} data bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2]))

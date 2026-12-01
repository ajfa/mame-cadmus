#!/usr/bin/env python3
# Builds a SIMH .tap image from the files of a PCS distribution tape dump: 1024-byte
# records, a tape mark after each file and a second one at the end. The files are taken
# as dumped (raw order; do not byte-swap them).
# Usage: make-tap.py out.tap file0 file1 ...
import struct, sys

REC = 1024
with open(sys.argv[1], "wb") as out:
    for name in sys.argv[2:]:
        d = open(name, "rb").read()
        for i in range(0, len(d), REC):
            r = d[i:i + REC]
            hdr = struct.pack("<I", len(r))
            out.write(hdr + r + (b"\0" if len(r) & 1 else b"") + hdr)
        out.write(struct.pack("<I", 0))
        print(name, len(d), "bytes", (len(d) + REC - 1) // REC, "records")
    out.write(struct.pack("<I", 0))
    out.write(struct.pack("<I", 0xffffffff))

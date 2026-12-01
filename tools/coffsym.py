#!/usr/bin/env python3
# Lists the sections and global symbols of a MUNIX COFF executable (big-endian 68k),
# for instance a kernel such as /unix, to match program counters against functions.
# Usage: coffsym.py file [substring]
import struct, sys


def read(path):
    d = open(path, "rb").read()
    magic, nscns, timdat, symptr, nsyms, opthdr, flags = struct.unpack(">HHIIIHH", d[:20])
    secs = []
    off = 20 + opthdr
    for i in range(nscns):
        name, paddr, vaddr, size, scnptr, relptr, lnnoptr, nreloc, nlnno, sflags = \
            struct.unpack(">8sIIIIIIHHI", d[off:off + 40])
        secs.append((name.rstrip(b"\0").decode(), paddr, vaddr, size, scnptr))
        off += 40
    syms = []
    strtab = symptr + nsyms * 18
    i = 0
    while i < nsyms:
        e = d[symptr + i * 18:symptr + i * 18 + 18]
        if e[:4] == b"\0\0\0\0":
            so = struct.unpack(">I", e[4:8])[0]
            end = d.index(b"\0", strtab + so)
            name = d[strtab + so:end].decode("latin1")
        else:
            name = e[:8].rstrip(b"\0").decode("latin1")
        value, scnum, typ, sclass, naux = struct.unpack(">IhHBB", e[8:])
        syms.append((value, scnum, sclass, name))
        i += 1 + naux
    return magic, secs, syms


if __name__ == "__main__":
    magic, secs, syms = read(sys.argv[1])
    print("magic %04x" % magic)
    for s in secs:
        print("section %-6s paddr %08x vaddr %08x size %08x offset %08x" % s)
    sub = sys.argv[2] if len(sys.argv) > 2 else None
    for v, sc, cl, n in sorted(syms):
        if cl != 2:
            continue
        if sub and sub not in n:
            continue
        print("%08x %2d %s" % (v, sc, n))

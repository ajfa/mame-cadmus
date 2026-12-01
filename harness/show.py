# Prints the tail of console.log with the parity bit stripped.
# Usage: show.py [chars] [marker]   (with a marker, prints from its last occurrence)
import os, sys

d = open(os.path.join(os.environ.get("CADMUS_WORK", "work"), "console.log"), "rb").read()
n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000
m = sys.argv[2].encode() if len(sys.argv) > 2 else b""
if m and m in d:
    d = d[d.rfind(m):]
print(bytes(b & 0x7f for b in d).decode("latin-1").replace("\r", "")[-n:])

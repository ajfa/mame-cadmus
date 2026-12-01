# Waits until console.log (parity stripped) contains TEXT after byte OFFSET.
# Usage: wait.py TEXT [timeout_s] [offset]   -> prints the offset just past TEXT; exit 1 on timeout.
# In TEXT, \n stands for a line feed (the guest ends lines with CR LF).
# TEXT starting with re: is a Python regular expression; group 1, if any, is also printed.
import os, re, sys, time

p = os.path.join(os.environ.get("CADMUS_WORK", "work"), "console.log")
arg = sys.argv[1]
if arg.startswith("re:"):
    rx = re.compile(arg[3:].encode("latin-1"))
else:
    rx = re.compile(re.escape(arg.replace("\\n", "\n").encode("latin-1")))
to = float(sys.argv[2]) if len(sys.argv) > 2 else 60
off = int(sys.argv[3]) if len(sys.argv) > 3 else 0
end = time.time() + to
while time.time() < end:
    d = bytes(b & 0x7f for b in open(p, "rb").read())
    m = rx.search(d, off)
    if m:
        print(m.end(), *(g.decode("latin-1") for g in m.groups()[:1]))
        sys.exit(0)
    time.sleep(0.5)
sys.exit(1)

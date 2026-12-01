# Console bridge for MAME's rs232 "pty" card: appends everything the guest prints to
# console.log and types whatever arrives on TCP 127.0.0.1:$CADMUS_PORT, one byte every 30 ms.
# Usage: bridge.py /dev/pts/N console.log
import os, select, socket, sys, tty

pts, logpath = sys.argv[1], sys.argv[2]
port = int(os.environ.get("CADMUS_PORT", "4591"))
fd = os.open(pts, os.O_RDWR | os.O_NOCTTY)
tty.setraw(fd)
log = open(logpath, "ab", buffering=0)
srv = socket.socket()
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("127.0.0.1", port))
srv.listen(4)
pending = b""
while True:
    r, _, _ = select.select([fd, srv], [], [], 0.03)
    if fd in r:
        try:
            d = os.read(fd, 4096)
        except OSError:
            break
        if not d:
            break
        log.write(d)
    if srv in r:
        c, _ = srv.accept()
        c.settimeout(2)
        try:
            while True:
                d = c.recv(4096)
                if not d:
                    break
                pending += d
        except socket.timeout:
            pass
        c.close()
    if pending:
        os.write(fd, pending[:1])
        pending = pending[1:]

# Types text on the guest console through the bridge.
# Usage: type.py TEXT   (\n and \r = Return, \xHH = that byte; other backslashes are typed as is)
import os, re, socket, sys

t = re.sub(r"\\x([0-9a-fA-F]{2})", lambda m: chr(int(m.group(1), 16)), sys.argv[1])
t = t.replace("\\n", "\r").replace("\\r", "\r").replace("\n", "\r").encode("latin-1")
s = socket.create_connection(("127.0.0.1", int(os.environ.get("CADMUS_PORT", "4591"))))
s.sendall(t)
s.close()

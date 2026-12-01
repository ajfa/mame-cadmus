#!/bin/bash
# Shuts MUNIX down cleanly and back to the MINITOR prompt, then stops MAME.
# Usage: shutdown.sh            from "Console Login:" (logs in as root, password cadmus)
#        shutdown.sh -s         from a root "# " prompt
. "$(dirname "$0")/common.sh"
PAUSE=3
MARK=$(logsize)
if [ "${1:-}" != -s ]; then
	sleep 3
	say 'root\n';   expect 'assword:' 60
	sleep 2
	say 'cadmus\n'; expect '# ' 60
fi
# Typing too early after a prompt is lost: getty and init flush the line.
sleep 3
say 'cd /; /etc/shutdown 0\n'
step '(y or n):' 'y\n' 120
expect 'SINGLE USER MODE' 300
expect '# ' 60
sleep 5
say '/etc/syshalt\n'
expect 'system shutdown successful' 120
expect '<- ' 120
echo "clean shutdown, MINITOR prompt reached"
bash "$HARNESS/stop.sh"

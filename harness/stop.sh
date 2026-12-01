#!/bin/bash
# Stops MAME and the console bridge started by start.sh. Shut the guest down first
# (shutdown.sh), or the next boot has to check the file systems.
. "$(dirname "$0")/common.sh"
cd "$CADMUS_WORK" || exit 0
kill "$(cat bridge.pid 2>/dev/null)" 2>/dev/null
kill "$(cat mame.pid 2>/dev/null)" 2>/dev/null
sleep 3
kill -9 "$(cat mame.pid 2>/dev/null)" 2>/dev/null
true

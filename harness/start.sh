#!/bin/bash
# Starts the Cadmus with no window and no sound, the console on a pty bridged to
# $CADMUS_WORK/console.log (output) and TCP $CADMUS_PORT (input), and returns.
# Usage: start.sh [extra MAME options, e.g. -hard1 disk.chd -tap munix.tap]
# Image paths are taken relative to the current directory.
. "$(dirname "$0")/common.sh"

args=()
for a in "$@"; do
	if [ -e "$a" ]; then args+=("$(readlink -f "$a")"); else args+=("$a"); fi
done
rompath=$(readlink -f "$CADMUS_ROMS")
mame=$(readlink -f "$CADMUS_MAME")
[ -x "$mame" ] || { echo "no MAME binary at $CADMUS_MAME (run build/build-unix.sh)"; exit 1; }

mkdir -p "$CADMUS_WORK/ini"
cd "$CADMUS_WORK"
printf '[ui]\nskip_warnings 1\n' > ini/ui.ini
: > console.log
before=$(ls /dev/pts)
nohup env -u DISPLAY -u WAYLAND_DISPLAY -u XDG_SESSION_TYPE SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
	"$mame" cadmus -rompath "$rompath" -inipath ini -rs232 pty \
	-video none -sound none -skip_gameinfo -verbose -autoboot_script "$HARNESS/monitor.lua" \
	"${args[@]}" > mame.out 2>&1 < /dev/null &
echo $! > mame.pid
new=
for i in $(seq 50); do
	new=$(comm -13 <(echo "$before" | sort) <(ls /dev/pts | sort) | grep -v ptmx | head -1)
	[ -n "$new" ] && break
	sleep 0.2
done
[ -n "$new" ] || { echo "MAME did not open a pty, see $CADMUS_WORK/mame.out"; exit 1; }
nohup python3 "$HARNESS/bridge.py" "/dev/pts/$new" console.log > bridge.out 2>&1 < /dev/null &
echo $! > bridge.pid
sleep 2
echo "MAME $(cat mame.pid), console /dev/pts/$new, input on TCP $CADMUS_PORT, $(grep -m1 'Current Videodriver' mame.out)"

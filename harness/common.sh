# Settings shared by the harness scripts (sourced, not run).
#
#   MAME_SRC      MAME tree built by build/build-unix.sh   (default: ./mame under the repository)
#   CADMUS_MAME   the cadmus binary                         (default: $MAME_SRC/cadmus)
#   CADMUS_ROMS   rompath holding cadmus/minitor_r900-323.bin (default: ./roms under the repository)
#   CADMUS_WORK   working directory: console log, disk copy, logs (default: ./work under the repository)
#   CADMUS_PORT   TCP port of the console bridge            (default: 4591)
#   CADMUS_FAST   1 = run unthrottled, many times faster than the real machine

HARNESS=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
REPO=$(cd "$HARNESS/.." && pwd)
MAME_SRC=${MAME_SRC:-$REPO/mame}
CADMUS_MAME=${CADMUS_MAME:-$MAME_SRC/cadmus}
CADMUS_ROMS=${CADMUS_ROMS:-$REPO/roms}
CADMUS_WORK=${CADMUS_WORK:-$REPO/work}
CADMUS_PORT=${CADMUS_PORT:-4591}
export CADMUS_WORK CADMUS_PORT

say() { python3 "$HARNESS/type.py" "$1"; }
logsize() { python3 -c 'import os,sys; print(os.path.getsize(sys.argv[1]))' "$CADMUS_WORK/console.log"; }
fail() {
	echo "$*" >&2
	python3 "$HARNESS/show.py" 1500 >&2
	exit 1
}
# expect TEXT [timeout_s]: waits for TEXT (or re:REGEX) after the last match and moves
# the mark past it; GOT holds the first regex group
expect() {
	local out
	out=$(python3 "$HARNESS/wait.py" "$1" "${2:-120}" "${MARK:-0}") || fail "timed out waiting for: $1"
	MARK=${out%% *}
	GOT=${out#* }
}
# step TEXT KEYS [timeout_s]: waits for TEXT, pauses, then types KEYS
step() { expect "$1" "${3:-120}"; sleep "${PAUSE:-2}"; say "$2"; }
# run 'COMMAND' NAME [timeout_s]: types COMMAND; echo NAME=$? and fails unless it is 0
run() {
	say "$1; echo $2=\$?\\n"
	expect "re:$2=([0-9]+)\r" "${3:-120}"
	[ "$GOT" = 0 ] || fail "$2 returned $GOT"
}

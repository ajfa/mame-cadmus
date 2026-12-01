#!/bin/sh
# Builds MAME with the PCS Cadmus driver on Linux (Ubuntu 22.04 tested).
#
#   MAME_SRC   MAME checkout to use or create        (default: ./mame under this repository)
#   JOBS       parallel compile jobs                 (default: free memory / 2.5 GB, at most the CPU count)
#
# Result: $MAME_SRC/cadmus
set -eu

REPO=$(cd "$(dirname "$0")/.." && pwd)
MAME_SRC=${MAME_SRC:-$REPO/mame}
MAME_COMMIT=812ca3447c89fea656da0767368123609b712b0d

if [ ! -e "$MAME_SRC/makefile" ]; then
	echo "fetching MAME $MAME_COMMIT into $MAME_SRC"
	git init -q "$MAME_SRC"
	# a stalled transfer (seen twice) is dropped after a minute and retried
	export GIT_HTTP_LOW_SPEED_LIMIT=1000 GIT_HTTP_LOW_SPEED_TIME=60
	for try in 1 2 3; do
		git -C "$MAME_SRC" fetch -q --depth 1 https://github.com/mamedev/mame.git "$MAME_COMMIT" && break
		[ $try = 3 ] && exit 1
		echo "fetch failed, retrying"; sleep 10
	done
	git -C "$MAME_SRC" checkout -q FETCH_HEAD
fi

mkdir -p "$MAME_SRC/src/mame/pcs"
cp "$REPO"/src/mame/pcs/*.cpp "$REPO"/src/mame/pcs/*.h "$MAME_SRC/src/mame/pcs/"
for p in "$REPO"/patches/*.patch; do
	if git -C "$MAME_SRC" apply --check "$p" 2>/dev/null; then
		git -C "$MAME_SRC" apply "$p"; echo "applied $(basename "$p")"
	elif git -C "$MAME_SRC" apply -R --check "$p" 2>/dev/null; then
		echo "already applied $(basename "$p")"
	else
		echo "cannot apply $(basename "$p")"; exit 1
	fi
done

if [ -z "${JOBS:-}" ]; then
	JOBS=1
	if [ -r /proc/meminfo ]; then
		JOBS=$(awk -v cpus="$(nproc)" '/MemAvailable/ { j = int($2 / 2621440); if (j < 1) j = 1; if (j > cpus) j = cpus; print j }' /proc/meminfo)
	fi
fi
echo "building with -j$JOBS"

# The Cadmus has no sound hardware, so the PipeWire backend is left out.
cd "$MAME_SRC"
make SUBTARGET=cadmus \
	SOURCES=src/mame/pcs/cadmus.cpp,src/mame/pcs/cadmus_qbus.cpp,src/mame/pcs/cadmus_sw.cpp,src/mame/pcs/cadmus_ts.cpp \
	NOWERROR=1 REGENIE=1 NO_USE_PIPEWIRE=1 -j"$JOBS"
ls -l "$MAME_SRC/cadmus"

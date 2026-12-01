#!/bin/sh
# Builds cadmus.exe (64-bit Windows) with MSYS2. Run it from an "MSYS2 MINGW64" shell
# that has the packages MAME's own build guide lists (git, make, the mingw-w64-x86_64 gcc
# toolchain and Python):  https://docs.mamedev.org/initialsetup/compilingmame.html
#
#   MAME_SRC   MAME checkout to use or create   (default: ./mame under this repository)
#   JOBS       parallel compile jobs            (default: 2; each one needs about 2.5 GB)
#
# Result: $MAME_SRC/cadmus.exe, which needs no DLL outside Windows itself.
set -eu

REPO=$(cd "$(dirname "$0")/.." && pwd)
MAME_SRC=${MAME_SRC:-$REPO/mame}
MAME_COMMIT=812ca3447c89fea656da0767368123609b712b0d
JOBS=${JOBS:-2}

# MAME's makefile tells Windows from the OS variable, which the MSYS2 profile clears.
export OS=Windows_NT
[ -n "${MINGW_PREFIX:-}" ] || { echo "run this from an MSYS2 MINGW64 shell"; exit 1; }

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
	# MSYS2 emulates symbolic links by copying, which makes a full checkout crawl;
	# the few links in MAME's tree are test files the build does not use.
	git -C "$MAME_SRC" -c core.symlinks=false checkout -q FETCH_HEAD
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

echo "building with -j$JOBS"
MINGW=$(cygpath -m "$MINGW_PREFIX")
cd "$MAME_SRC"
make SUBTARGET=cadmus \
	SOURCES=src/mame/pcs/cadmus.cpp,src/mame/pcs/cadmus_qbus.cpp,src/mame/pcs/cadmus_sw.cpp,src/mame/pcs/cadmus_ts.cpp \
	PTR64=1 MINGW64="$MINGW" TOOLCHAIN="$MINGW/bin/" \
	NOWERROR=1 REGENIE=1 -j"$JOBS"
ls -l "$MAME_SRC/cadmus.exe"

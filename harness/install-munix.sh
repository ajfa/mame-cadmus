#!/bin/bash
# Installs MUNIX V.3-3.1 from the distribution tape onto a new 131 MB disk, with no window.
# Usage: install-munix.sh munix.tap [disk.chd]      (disk default: $CADMUS_WORK/munix.chd)
#
# Needs chdman (CHDMAN, else the one in PATH, else $MAME_SRC/chdman). With CADMUS_FAST=1
# it took under 5 minutes on a 16-thread desktop. The steps, and why each one
# is there, are in docs/INSTALL.md.
. "$(dirname "$0")/common.sh"
set -u
TAPE=$(readlink -f "${1:?usage: install-munix.sh munix.tap [disk.chd]}")
DISK=${2:-$CADMUS_WORK/munix.chd}
CHDMAN=${CHDMAN:-$(command -v chdman || echo "$MAME_SRC/chdman")}
[ -f "$TAPE" ] || { echo "no tape image $TAPE"; exit 1; }
[ -e "$DISK" ] && { echo "$DISK exists, not overwriting it"; exit 1; }
mkdir -p "$(dirname "$DISK")"
"$CHDMAN" createhd -o "$DISK" -chs 823,10,32 -ss 512 -c none || exit 1
DISK=$(readlink -f "$DISK")
t0=$(date +%s)
log() { echo "[$(( $(date +%s) - t0 )) s] $*"; }

bash "$HARNESS/start.sh" -hard1 "$DISK" -tap "$TAPE" || exit 1
MARK=0
PAUSE=2

log "MINITOR: load the startup kernel from tape file 1"
# the autoboot fails on the blank disk and leaves the monitor at its prompt
expect 'cannot open sw/unix' 300
step '<- ' 'l ts(0,1)\n'
step 'coldstart (check, mkfs, restor) (y/n) :' 'y\n' 300

log "check: format drive 0"
step 'select function:' 'c\n'
step '| exit' 'sw(0)\n'
step 'Ignore old bad sector info' 'y\n'
step 'format the drive ?' 'y\n'
step 'Continue ? (y/n) :' 'y\n'
step 'bad sector scan ?' 'n\n' 3600
step 'media defect list onto disk?' 'n\n'
step '| exit' 'exit\n'

log "mkfs: root file system, 16384 sectors"
step 'select function:' 'm\n'
step '(counted in 512 Byte Blocks) :' '16384\n'
step 'file system:' 'sw(0,0)\n'

log "restor: root file system from tape file 2"
step 'select function:' 'r\n'
step 'Tape?' 'ts(0,2)\n'
step 'Disk?' 'sw(0,0)\n'
step 'Last chance before scribbling on disk.' '\n'
expect 'End of tape' 3600

log "start UNIX single user, root sw0.0, swap sw0.2"
step 'select function:' 'q\n'
step 'Start UNIX (y/n) :' 'y\n'
step 'root device (hk iw sw ):' 'sw\n' 600
step 'minor device):' '0\n' 300
step 'swap device (hk iw sw ):' 'sw\n' 300
step 'minor device):' '2\n' 300
step '(swplo):' '0\n'
step '(nswap):' '30720\n'
step '(j/n):' 'n\n' 600
expect 'init 2'
expect '# '
sleep 3

log "cold.sh, adapted to the TS11 tape: disks, /usr, filesets 1 to 7"
# PCS read the filesets from the ICC cartridge (/dev/nris0); here they come from the
# TS11 (/dev/nrmt0). cpio stops at its TRAILER, so the rest of each file is skipped with
# dd. The part after the filesets (newconf, make, rc edits) is done by hand below.
# The terminal driver keeps at most 256 characters per line: longer input is dropped,
# hence the sed program is written one short line at a time.
run "echo 's#make -s IS#make -s TS#' > /tmp/cold.sed" ED1
run "echo 's#^</dev/ris0#dd if=/dev/rmt0 of=/dev/null bs=1k count=1#' >> /tmp/cold.sed" ED2
run "echo 's#isctrl -s#dd if=/dev/nrmt0 of=/dev/null bs=10k#' >> /tmp/cold.sed" ED3
run "echo 's#cpio -idmS </dev/nris0#cpio -idm </dev/nrmt0; dd if=/dev/nrmt0 of=/dev/null bs=10k#' >> /tmp/cold.sed" ED4
run "echo '/^echo \"generate conf.h/,\$d' >> /tmp/cold.sed" ED5
run 'sed -f /tmp/cold.sed /etc/coldstart/cold.sh > /tmp/cold.sh' SED
say 'sh /tmp/cold.sh; echo COLD=$?\n'
step '(max. 8 chars, no special chars):' 'cadmus\n'
step 'file server for diskless nodes ? (y/n) :' 'n\n'
expect 'read fileset 7' 7200
expect 're:COLD=([0-9]+)\r' 7200
[ "$GOT" = 0 ] || fail "cold.sh returned $GOT"
sleep 2

log "newconf: kernel configuration for this machine"
say 'COLDSTART=yes; export COLDSTART; cd /usr/sys; /etc/coldstart/newconf af cadmus; echo NEWCONF=$?\n'
step '(y/n)' 'y\n' 600
expect 're:NEWCONF=([0-9]+)\r' 600
[ "$GOT" = 0 ] || fail "newconf returned $GOT"
sleep 2

# newconf also finds boards this machine does not have: drop them
run 'cp conf.h conf.h.newconf' CP
say 'ed - conf.h\n'
for c in 'g/^#define BIP /d' 'g/^#define NBIP /d' 'g/^#define NCGS4600 /d' \
	'g/^#define ICC_SCC /d' 'g/^#define ICC_UNISON /d' 'w' 'q'; do
	sleep 2; say "$c\\n"
done
sleep 3

# no terminals on the absent boards; a getty on the console instead
run 'cp /etc/inittab /etc/inittab.newcon' CP
say 'ed - /etc/inittab\n'
for c in 'g/^tia:/d' 'g/^tib:/d' 'g/^bip[0-3]:/d' '/^pf:/a' \
	'co:2:respawn:/etc/getty console console' '.' 'w' 'q'; do
	sleep 2; say "$c\\n"
done
sleep 3

log "make: link the kernel"
run 'cd /usr/sys; make -s' MAKE 7200
run 'mv /newunix /unix; ls -l /unix' MV

log "boot straight to multi user, with no questions"
run 'cp /etc/bcheckrc /etc/bcheckrc.orig; cp /etc/inittab /etc/inittab.monous' CP
say 'ed - /etc/bcheckrc\n'
for c in '/^# \*\*\*\* Check date/;/^done/d' '/^while :/;/^done/d' \
	'g/fsck -q -D/s/fsck -q -D/fsck -y -q -D/' 'w' 'q'; do
	sleep 2; say "$c\\n"
done
sleep 3
say 'ed - /etc/inittab\n'
for c in 'g/^ll:s:initdefault:/s//ll:2:initdefault:/' 'w' 'q'; do
	sleep 2; say "$c\\n"
done
sleep 3
run 'grep initdefault /etc/inittab' GREP

log "root password: cadmus"
say 'passwd root\n'
step 'New password:' 'cadmus\n' 60
step 'Re-enter new password:' 'cadmus\n' 60
sleep 5

log "halt"
run 'cd /; /etc/umount /dev/sw0.3; sync; sync' UMOUNT 300
say '/etc/syshalt\n'
expect '<- ' 600
bash "$HARNESS/stop.sh"
cp "$CADMUS_WORK/console.log" "$CADMUS_WORK/install.log"

log "first boot from disk"
bash "$HARNESS/start.sh" -hard1 "$DISK" || exit 1
MARK=0
expect 'Console Login:' 1200
bash "$HARNESS/shutdown.sh"
log "installed: $DISK"

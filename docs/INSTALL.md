# Installing MUNIX V.3-3.1

`harness/install-munix.sh` does all of this with no window. This page is the same
procedure by hand, with the reason for each departure from PCS's own instructions.

## The tape

Unpack `cadmus_install.7z` (see `NOTICE.md`) and build a SIMH tape image from files 0 to
11, in order, as they come (they are not byte swapped):

    python3 tools/make-tap.py munix.tap 0 1 2 3 4 5 6 7 8 9_restored 10 11

| File | Contents |
|---|---|
| 0 | `icckernel`, firmware for the ICC board |
| 1 | the startup kernel, with the coldstart menu |
| 2 | the root file system, for `restor` |
| 3 to 9 | filesets 1 to 7, cpio archives |
| 10, 11 | not read by the installer |

File 9 (fileset 7, the manual pages) is damaged in the dump after its first 64 KB.
cpio stops there with `Out of sync.  bad magic number/header.` and the installation goes
on without the manual pages.

A raw dump of a PCS tape looks byte swapped. It is not: the QBUS moves 16-bit words with
the first tape byte in the low byte, so the 68020 sees the bytes in their original order,
and the archives must be read with `cpio -idm`, not with the `-S` (swap) that PCS's
script uses for its cartridge drive.

## Disk and machine

    chdman createhd -o munix.chd -chs 823,10,32 -ss 512 -c none

That is the geometry of a Fujitsu M2322, which PCS sold as the WD82 (131 MB).

    cadmus cadmus -hard1 munix.chd -tap munix.tap -rs232 pty   (or with the terminal window)

## In MINITOR

On a blank disk the autoboot fails and leaves the `<-` prompt.

    <- l ts(0,1)
    coldstart (check, mkfs, restor) (y/n) : y
    select function: c
    : sw(0)
    Ignore old bad sector info (if present) ? (y/n) : y
    Do you want to format the drive ? (y/n) : y
    All data on drive will be lost ! Continue ? (y/n) : y
    Do you want a bad sector scan ? (y/n) : n
    Do you want to enter the media defect list onto disk? (y/n) : n
    : exit
    select function: m
    file system size (counted in 512 Byte Blocks) : 16384
    file system: sw(0,0)
    select function: r
    Tape? ts(0,2)
    Disk? sw(0,0)
    Last chance before scribbling on disk.          (Enter)
    End of tape                                     (that is success)
    select function: q
    Start UNIX (y/n) : y
    please enter type of root device (hk iw sw ): sw
    what unit (i.e. minor device): 0
    please enter type of swap device (hk iw sw ): sw
    what unit (i.e. minor device): 2
    where does swap area start (swplo): 0
    how many blocks in swap area (nswap): 30720
    Wollen Sie in den Multi-user Modus gehen? (j/n): n

The disk is partitioned as `sw0.0` root (16384 sectors), `sw0.2` swap (30720) and
`sw0.3` `/usr`.

## In single user mode

PCS's `/etc/coldstart/cold.sh` reads the filesets from the cartridge drive on the ICC
board (`/dev/nris0`), which is not emulated. A copy of it is pointed at the TS11:

    sed -e 's#make -s IS#make -s TS#' \
        -e 's#^</dev/ris0#dd if=/dev/rmt0 of=/dev/null bs=1k count=1#' \
        -e 's#isctrl -s#dd if=/dev/nrmt0 of=/dev/null bs=10k#' \
        -e 's#cpio -idmS </dev/nris0#cpio -idm </dev/nrmt0; dd if=/dev/nrmt0 of=/dev/null bs=10k#' \
        -e '/^echo "generate conf.h/,$d' /etc/coldstart/cold.sh > /tmp/cold.sh
    sh /tmp/cold.sh

- `make -s TS` creates `/dev/rmt0` and `/dev/nrmt0` (no rewind).
- The first `dd` rewinds the tape; each `dd` on `nrmt0` skips one file.
- cpio stops at its `TRAILER!!!` entry, before the end of the tape file; the `dd` after
  it skips the rest, up to the tape mark.
- The terminal driver keeps at most 256 characters per input line and drops the rest.
  The script writes the sed program into a file one short line at a time.

It asks for the machine name (`cadmus`) and whether it serves diskless nodes (`n`), finds
the disk, makes the swap and `/usr` file systems and reads the seven filesets. The rest
of `cold.sh`, deleted above, builds the kernel; that is done by hand:

    COLDSTART=yes; export COLDSTART
    cd /usr/sys; /etc/coldstart/newconf af cadmus
    Shall console remain on the actual device ? (y/n) : y

newconf also finds boards that are not there: four BIP graphics boards, a CGS4600 and an
ICC board with SCC and UNISON channels. Out of `/usr/sys/conf.h` they go (the generated
file is kept as `conf.h.newconf`):

    #define BIP ...  #define NBIP ...  #define NCGS4600 ...  #define ICC_SCC ...  #define ICC_UNISON ...

and out of `/etc/inittab` the `tia`, `tib` and `bip0` to `bip3` lines, with a getty on
the console added after the `pf` line (kept as `/etc/inittab.newcon`, the 14 character
limit of the file system cuts `.newconf`):

    co:2:respawn:/etc/getty console console

Then:

    cd /usr/sys; make -s; mv /newunix /unix

## Booting without questions

As shipped, every boot stops in single user mode and asks whether to go multi user,
asks to confirm the date, and asks before repairing each file system. The installer
script changes three things, keeping the originals:

- `/etc/inittab` (copy `/etc/inittab.monous`): `ll:s:initdefault:` becomes
  `ll:2:initdefault:`.
- `/etc/bcheckrc` (copy `/etc/bcheckrc.orig`): the date check loop and the loop that
  asks before checking are deleted, and `fsck -q -D` becomes `fsck -y -q -D`.
- `passwd root` sets the password `cadmus`. Without one, the first login asks for it.

## Shutting down

    cd /; /etc/shutdown 0                         answer y
    INIT: SINGLE USER MODE                        wait for the # prompt
    /etc/syshalt
    NOTICE: system shutdown successful
    <-                                            the MINITOR prompt; MAME can be closed

Text typed right after `Console Login:` or right after `INIT: SINGLE USER MODE` is lost:
getty and init flush the line when they start. `harness/shutdown.sh` waits a few seconds
at each prompt.

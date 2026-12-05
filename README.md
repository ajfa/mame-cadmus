# PCS Cadmus driver for MAME

A MAME driver for the PCS Cadmus, a 68020 Unix workstation built on DEC's QBUS by PCS of
Munich in the 1980s. It boots the MINITOR-32 monitor ROM, installs MUNIX V.3-3.1 (PCS's
System V) from the original distribution tape with PCS's own installer, and runs it in
multi user mode: login on the console, `cc`, the usual System V commands, clean shutdown
back to the monitor.

No emulator ran this machine before. The driver was written from the MINITOR and MUNIX
kernel sources that Holger Veit reconstructed in
[hveit01/pcs-munix](https://github.com/hveit01/pcs-munix).

    Minitor-32 1.2 (11 Sep 86)
    Serial Number 9179, Ethernet address 080027009179
    Autoboot - Hit any key to break
    Console is on SCO
    l sw/unix
    MUNIX V.3/32 version = 'V.3-3.1' release = 'Jun 88'
    ...
    cadmus (this is MUNIX V.3-3.1,  25-Aug-88)
    Console Login:

## What is emulated

| Part | Source file |
|---|---|
| 68020 + 68881, PCS MMU (VAX style page tables, per page usage bits), processor control and error registers, MC68901 MFP with the console and the date clock, 50 Hz line clock | `src/mame/pcs/cadmus.cpp` |
| QBUS: I/O page, interrupt vectors, DMA through the map registers | `cadmus_qbus.cpp` |
| Spectra Logic disk controller (RH70/RM05 registers) with a Fujitsu M2322 / PCS WD82, 131 MB | `cadmus_sw.cpp` |
| TS11 tape (SIMH `.tap` images) | `cadmus_ts.cpp` |

Not emulated: the BMT graphics display, the ICC communications board and its cartridge
tape, Ethernet. `docs/HARDWARE.md` has the details that cost the most time.

## What you need

This repository holds no PCS software. You need:

- the MINITOR ROM `minitor_r900-323.bin`, from
  [hveit01/pcs-munix](https://github.com/hveit01/pcs-munix/tree/main/usr/src/stand/cmd),
  placed as `roms/cadmus/minitor_r900-323.bin`;
- the MUNIX tape dump `cadmus_install.7z` from
  <http://osarchive.ftp.sh/apps/cadmus_install.7z>;
- `chdman`, the disk image tool that comes with MAME, to create the disk.

## Building

Both scripts fetch MAME at a fixed commit (`812ca344`, 30 November 2026) into `./mame`,
copy the driver in, apply the two patches under `patches/` and build only this machine.

**Linux** (tested on Ubuntu 22.04 with gcc 11.4: about 20 minutes with two jobs):

    build/build-unix.sh                 # -> mame/cadmus

**Windows** (64 bit), in an *MSYS2 MINGW64* shell with MAME's build packages (tested on
Windows 11 with MSYS2's gcc 16.2: about 36 minutes with two jobs, checkout included):

    build/build-windows.sh              # -> mame/cadmus.exe

The `.exe` needs no DLL outside Windows itself.

Both builds were checked the same way: the binary installed MUNIX from the tape with
`harness/install-munix.sh` (Linux), or ran an installed disk through
`pack/test-pack.ps1` (Windows), from boot to login to shutdown.

The patches: `0001` adds the machine to `mame.lst`; `0002` makes MAME honour
`skip_warnings` in `ui.ini`, so the red "this system is not working" page can be turned
off (at this commit MAME ignores that option).

## Installing MUNIX

    mkdir -p roms/cadmus && cp minitor_r900-323.bin roms/cadmus/
    7z x cadmus_install.7z -otape
    python3 tools/make-tap.py munix.tap tape/0 tape/1 tape/2 tape/3 tape/4 tape/5 \
        tape/6 tape/7 tape/8 tape/9_restored tape/10 tape/11
    CADMUS_FAST=1 harness/install-munix.sh munix.tap work/munix.chd

The script formats the disk, restores the root file system from the tape, reads the
seven filesets, configures and links a kernel for this machine, sets the root password
to `cadmus`, and boots the result once to `Console Login:` and back down. It runs with no
window (`-video none`, SDL dummy drivers) and drives the console through a pty. With
`CADMUS_FAST=1` the whole run, from the blank disk to the shutdown after the first boot,
took about 4 minutes on a 16-thread desktop.
`docs/INSTALL.md` is the same procedure by hand, with the reason for every change to
PCS's own steps.

## Running

With a window, from the MAME tree:

    mame/cadmus cadmus -rompath roms -hard1 work/munix.chd -skip_gameinfo

Log in as `root`, password `cadmus`. Shut down with `cd /; /etc/shutdown 0`, `y`, wait for
the `#` after `INIT: SINGLE USER MODE`, then `/etc/syshalt`, and close MAME at the `<-`
prompt.

Without a window, `harness/start.sh -hard1 work/munix.chd` starts it with the console on
`work/console.log` and keyboard input through `harness/type.py`;
`harness/shutdown.sh` logs in and shuts down cleanly.

## Windows pack

`pack/make-pack.ps1` puts `cadmus.exe`, the ROM and an installed disk into a folder that
runs with a double click on `start-cadmus.bat`; `pack/instructions.txt` is the user's
guide that goes in it. `pack/test-pack.ps1` boots a copy of that folder through its own
launcher with no video, logs in, runs two commands, shuts down to the monitor and leaves
a screenshot of each stage.

## Known problems

- Text typed while getty or init start (right after `Console Login:` or
  `INIT: SINGLE USER MODE`) is lost: they flush the line.
- Once, during a shutdown driven by a script typing fast, the console stopped taking
  input. The kernel's console interrupt handler can return without reading the receive
  register; this was seen once and not reproduced.
- MUNIX takes two digit years from 1970 on. The emulated clock hands it the year
  between 1970 and 1999 that has the same calendar as the current one (2026 shows as
  1998).
- The manual pages are not installed: that fileset is damaged in the tape dump.

## Where to look

- [hveit01/pcs-munix](https://github.com/hveit01/pcs-munix): the reconstructed MINITOR
  and MUNIX kernel sources; the device drivers under `usr/sys/io` are the best
  description of the hardware there is.
- [osarchive.ftp.sh/apps](http://osarchive.ftp.sh/apps/): the tape dump.

## License

BSD-3-Clause, the license of MAME's drivers. See `LICENSE`, and `NOTICE.md` for the
material that is not part of this repository.

## AI assistance

Written with the help of Claude (Anthropic).

# Hardware notes

The address map, the MMU formats and the interrupt levels are at the top of
`src/mame/pcs/cadmus.cpp`. This page is what the sources do not say plainly, or what
broke on the way.

## CPU and MMU

- The MMU sits outside the 68020: every access goes through `translate()` in the driver,
  and a fault ends in `set_buserror_details(va, rw, fc, true)` so the CPU builds a
  restartable format A/B frame. `set_emmu_enable(true)` has to be called in
  `machine_start`: the CPU's own start clears it, and set earlier the bus errors are
  silently never taken.
- User space: one 16-bit PTBR entry per 1 MB segment (0xc000 = valid, page table address
  in 1 KB units), 256 PTEs per page table. System space from 3f800000: one SPT entry per
  4 KB page.
- PTE: valid bit 31, protection in bits 30 to 28 (4 user, 2 write, 1 read), offboard
  bit 27, page frame in bits 11 to 0.
- ESR (3ffe8002, cleared by reading it): 1 not valid, 4 write protected, 8 invalid,
  0x10 not user, 0x20 megapage, 0x40 timeout.
- The hardware keeps a byte per page frame at 3ffd8000: an access ORs in 0x83, a write
  0x87. Page usage counters at 3ffd9000 go down by one on each write to them.

## Interrupts

- PCR (3ffe8000) bit 2 enables the 50 Hz line clock (autovector, level 3); bit 3 lets
  QBUS (level 4) and MFP (level 5) requests reach the CPU at all. MUNIX writes 0x29,
  MINITOR 0x21. Without the bit 3 gate, `/etc/syshalt` killed the monitor: a pending MFP
  request reached it on a vector it never initialised.
- The RESET instruction resets the MFP and every QBUS card. MUNIX executes it in
  `prom_cold` (`usr/sys/os/mch.s`) before jumping back into the monitor.
- The QBUS acknowledges the lowest requesting slot first.

## Console and clock

- MC68901 MFP at 3ffe0000 (odd bytes), 3.6864 MHz; timer D drives the receive and
  transmit clocks at 9600 baud.
- The date clock is a 4-bit chip on the MFP's GPIP lines (bits 0-3 data, 4 read, 5 write,
  6 address, 7 ready). MUNIX keeps two digit years from 1970, so the driver hands it the
  year between 1970 and 1999 with the same calendar as the real one (it subtracts 28
  from years from 2000 on), in UTC; MUNIX applies MEZ itself.

## Disk: Spectra Logic controller

- RH70/RM05 register layout at 017776700, vector 0254. The geometry lives in the
  controller's EEPROM: 'SW' at bytes 1024/1025, then cylinders, heads and sectors (see
  `cadmus_sw.cpp`). The drive is a Fujitsu M2322 (PCS WD82), 823 x 10 x 32 x 512.
- Writing GO must clear TRE and NED. MUNIX probes the absent unit 1 at boot; a TRE left
  over from that failed the first real transfer.

## Tape: TS11

- 017772520, vector 0224, the usual command packet and message buffer protocol.
- Command 013 (initialise) must not move the tape. MUNIX issues it on every open, also
  of the no-rewind device, and rewinding there made `/dev/nrmt0` useless.
- The distribution was made for a streaming cartridge, where a read of any length
  returns that many bytes. cpio reads 512 bytes at a time from 1 KB records, so the
  driver joins records and keeps what a read did not take for the next one. A real TS11
  stops at each record boundary.
- Byte order: QBUS words carry the first tape byte in their low byte. A raw dump of a
  PCS tape looks byte swapped, but through the driver the 68020 gets the bytes in order;
  cpio needs no `-S`.

## Known problem

The kernel's console receive handler can return without reading the receive data
register. Once, with a script typing fast during a shutdown, the console stopped
taking input after that.

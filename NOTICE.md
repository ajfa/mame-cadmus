# Third-party material

Nothing below is part of this repository.

- **The MINITOR-32 boot ROM** (`minitor_r900-323.bin`, 65536 bytes, CRC32 96ad4ec6,
  SHA-1 f53bd1797131abb012f20cb59ae75f2e85d581c0) is published by Holger Veit in
  <https://github.com/hveit01/pcs-munix>, under `usr/src/stand/cmd/`. The same repository
  holds the reconstructed MINITOR and MUNIX kernel sources that this driver was written
  from. PCS owned the original software.

- **The MUNIX V.3-3.1 distribution tape** is the dump `cadmus_install.7z` published at
  <http://osarchive.ftp.sh/apps/cadmus_install.7z>: tape files 0 to 13 (12 and 13 are
  empty; file 9 comes as `9_restored`). MUNIX is PCS software.

- **MAME** is fetched from <https://github.com/mamedev/mame> at the commit named in the
  build scripts. The two files under `patches/` change MAME's own sources and fall under
  MAME's license, BSD-3-Clause for both files touched.

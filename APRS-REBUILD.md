# GOGUFW APRS Messenger reconstruction
Independent build of GOGUFW 5.1.0 / F4HWN 7.0.0 with resident APRS.
The original v0.1.0 base commit was absent. Recovered cumulative patches,
v0.2.3 binary layout and structured-screen source backups were used to rebuild
the missing integration and flash journal. This is a reconstruction, not a
bit-identical checkout. Host tests and ARM linkage do not replace radio testing.

Build: Arm GNU Toolchain xPack 15.2.1, CMake, Ninja, Python 3.
`cmake --preset GOGUFW-aprs-baseline`
`cmake --build --preset GOGUFW-aprs-baseline`

Tests:
`ASAN_OPTIONS=detect_leaks=0 python3 tests/aprs/run.py`
`sh tests/aprs/view/run-view-tests.sh`

Storage (physical, shared across multiboot slots): old FSK 0x1B2000–0x1B5FFF
untouched; APRS two 8KiB journals 0x1B6000–0x1B9FFF; packet ring
0x1BA000–0x1C1FFF; guard starts 0x1C2000. Existing APRS v0.2.3 header magic
0x41505232, 144-byte header; 128-byte record stride at bank+256, magic
0x41505332, 92-byte SMS body, order field at byte 88. Drafts are ignored.
Log APL1 header 22 bytes and 352-byte stride. No changes to other slots'
configuration banks or assets. The layout is checked at compile time.

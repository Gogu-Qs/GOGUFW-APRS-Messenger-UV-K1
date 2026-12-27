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

## v0.3.1
- Position, Mic-E, NMEA and Other have individual filters. Legacy profiles
  inherit Mic-E from Position and NMEA from Other once using a schema marker
  in the previous two reserved bytes at offsets 122–123. Existing bit positions,
  frequency offset, profile size, journal CRC/layout and log layout are unchanged.
- 188 displayable bitmap labels, stored in the external asset pack. Reserved
  symbols are identified or labelled with the legacy artwork meaning.
- Position comments: up to 46 visible characters with compass in log, up to 78
  in preview; more without a compass. Full payload remains in RAW.
- Small body fonts for weather and position; compact compass unchanged.
- CHIRP UART/USB-serial EEPROM commands at virtual alias 0xF000 (exactly 128
  bytes), never a physical flash address. The two wire signature bytes convey
  CALL TX tone and volume. The firmware restores the persistent schema and
  commits only through the existing power-safe profile journal, preserving SMS
  and logs. Partial or invalid profile writes fail; upload verifies read-back.
  Driver does not access the old Messenger mirror. Channel record reserved
  offsets and key action IDs remain stable for other multiboot editions.
- CHIRP: use GOGUFW_APRS_Messenger_v0.3.1_chirp_module.py via developer-mode
  Load Module, download from the radio before editing, and upload with the
  matching v0.3.1 firmware and assets. No physical radio/CHIRP GUI test here.

Additional tests: `python3 tests/aprs/test_chirp_module.py` (mock CHIRP and
radio, including wrong-firmware guard and edited-field merge); the host NOR
tests exercise the actual firmware's profile import/export and interruption.

## v0.3.2
- Text rows in decoded and raw packet views are separated by at least one
  pixel, including descenders; no text in the footer.
- Smaller GeoNav-style compass with 16 thick, clearly differentiated arrow
  assets in external flash. The numeric bearing remains exact.
- Position preview emphasizes distance and bearing; weather preview emphasizes
  temperature, humidity, wind speed and pressure with the existing bold font.
  Log retains the small font. Position view combines latitude/longitude;
  visible position comment length with compass is up to 42 characters in Log
  and 74 in Preview. Longer text remains available in RAW.
- APRS preview timeout is ten seconds. Prevent normal idle power save from
  cutting the preview short; exiting idle main display still dismisses it.
- No EEPROM, journal, packet ring, CHIRP protocol or filter changes.
  The v0.3.1 CHIRP module remains compatible.

## v0.3.3 — RX initialization hotfix
- The asset loader returns zero bytes when a new firmware first boots before
  its external asset pack has been uploaded and validated. The resident modem
  previously copied its 56-byte correlation table then and did not reload it
  on subsequent asset validation. Carrier detection and RX LED could still
  work, but AFSK demodulation could not. Reproduced with the host sample test
  mocking invalid assets; the unpatched decoder fails that test.
- Keep only the 56 essential modem coefficients in internal read-only flash
  and initialize the decoder independently of the asset loader. Display
  assets stay external. No changes to filters, RF watch, UI, persistent
  records or CHIRP. Hardware confirmation on the affected radio is pending.

## v0.3.4 — APRS Log views and macOS verification
- Native macOS Clang host tests now omit ELF-only section attributes and the
  Linux-only `-no-pie` option. Firmware cross-build section placement is
  unchanged; the first-boot RX coefficients remain in internal flash.
- When UV Studio validates a newly written asset pack for the running slot,
  the resident APRS decoder is reinitialized immediately; a power cycle is
  no longer required to begin receiving. AppPrev now remains visible for
  eight seconds instead of ten.
- APRS Log position and weather values use the same bold emphasis as AppPrev.
  Weather details use two footer-safe pages. Long structured packet text uses
  short F for `F:1/N` pages; `*` remains the structured/RAW toggle, and RAW
  retains its independent paging.

## v0.3.5 — UV-K1
- Adapt the UV-K10 Pro live squelch check after retuning, 180/280 ms voice
  windows, dual-watch and sleep guards to the UV-K1 TIM2/PA4 receiver.
  Carrier alone extends acquisition briefly. Bell 202 flag trains and
  plausible frames keep the APRS window open up to its existing limit.
- Use the K10 Pro idle APRS icon. In TO, tap 1 in letter mode for a dash,
  hold for digit 1. An accepted send opens the newest Sent row while
  delivery is pending. Cancel still returns to the original Log packet.
- Direction repeats work in all three lists and readers. The 8-sector
  packet ring uses an 11-byte RAM validity map rebuilt at open. A read
  checks the selected record's CRC. An expired selection returns to the
  list with EXPIRED. Storage addresses and on-flash formats are unchanged.
- Weather shows temperature, humidity, wind direction/speed and pressure
  together. F opens location when present. Star toggles RAW.
- Bench checks pending on UV-K1: voice RX on A/B with APRS enabled,
  CTCSS/DCS, power save, PTT, asset install, packet hold and log rollover.

## v0.3.6 — UV-K1 APRS receive fix
- The v0.3.5 activity check treated AX.25 destination padding as loss of
  modem activity. Accept shifted spaces after the first character during
  acquisition. Full address and FCS checks still run on the received frame.
- With synthetic Bell 202 audio, the v0.3.5 watch left at 620 ms on APZK5.
  The same frame completes at 790 ms with this fix. tests/aprs/run.py
  exercises the decoder and watch together with direct and routed packets.
  Verify on hardware with APRS FREQ 144.850 MHz on both stations.

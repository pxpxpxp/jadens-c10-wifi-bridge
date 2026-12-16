# Browser and firmware review

## Browser changes
- Separate AirPrint and Wi-Fi rollback choices with explicit per-attempt consent.
- Verify all segment sizes and SHA-256 values before connecting the ESP loader.
  Reject the wrong chip or flash size before writing. No erase-all. Split offsets
  prevent writing the NVS sectors at 0x9000–0xdfff, unlike treating a padded image
  as one write from address zero. Check each write with esptool-js device MD5.
- Provision over USB only after a supported firmware status response. Keep the
  page local, clear the password field, and don't echo the password into the UI.
- AirPrint 1.0 can identify itself on demand but does not return live Wi-Fi or
  USB state through that command. Do not show “ready” from that reply alone.
- USB host/PSRAM initialization, IPP/mDNS discovery, real flash, label cut/feeds,
  and recovery timing need a physical test. A write report is not paper output.

## Fresh evidence
- Chromium page flow through the loopback launcher with mocked Web Serial and
  ESP loader; confirmations, wrong chip/flash size, canceled chooser, tampered
  download, both offset sets, provisioning, status and failed-write recovery.
- Node regression checks the original esptool-js hash, all image digests,
  NVS exclusion, and the simulated setup paths.
- Original ESP images checked for target, flash header, checksum and valid
  partition layout. Both CLI flash layouts were dry-run on a mock.
- Host C and IPP tests covered exact 4×6, Letter/A4/landscape fit, URF/PWG,
  repeated and chunked jobs, rejected malformed rasters, and recovery latch.
  The Linux IPP host tests also ran under AddressSanitizer and UndefinedBehaviorSanitizer
  (leak detection off). This does not validate ESP32/FreeRTOS behavior.
- Maintained the Wi-Fi bridge policy tests as a separate baseline.

## Closed in 0.2.2; hardware gates remain
The old board webpage rendered print-job names as HTML. The 0.2.2 image from
the patched ESP32 build serves static plain text at the root and does not
display job metadata. The original IPP and mDNS paths remain in the firmware.
The host IPP suite and static text response check passed on the changed source.
AirPrint 1.0 retains this change. Network back-pressure, cancellation concurrency, interrupted USB delivery, and
reconnection still need to be tested on the board.

Re-run local logic tests with `node tests/smoke.mjs` and `node tests/loader.mjs`.
For the Chromium flow, install Playwright, set `CHROMIUM_PATH` to your Chromium
executable, and run `node tests/browser.cjs`. The C test runner is `sh Source/test.sh`.

## Rebuild evidence
- The exact 0.2.2 ESP32-S3 image compiled with PlatformIO / ESP-IDF 5.5.0. Verified DIO/80 MHz, 16 MB flash, octal PSRAM configuration and 115200 UART.
- All rollback segments match the published 0.1.2 flash image byte for byte at their original offsets.
- The vendored esptool-js write path passed simulated ROM checks for padding, compression and each segment’s flash MD5.

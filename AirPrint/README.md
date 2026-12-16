# AirPrint 0.2.2 beta

[Desktop Chrome or Edge browser flasher](https://pxpxpxpxp.github.io/jadens-c10-wifi-bridge/airprint/). The standalone page embeds the verified AirPrint and rollback images; it uses no third-party runtime requests. Use only on a trusted LAN.

`upstream/` is the corresponding firmware source, with its MIT license. See `BUILD.txt` and `REVIEW.md`. Run `sh tests/test.sh` here for the C raster and local IPP tests. The USB recovery unit test can be compiled with `cc -Iupstream/src tests/test_recovery.c -o /tmp/c10-recovery`, then run `/tmp/c10-recovery`. The additional image/CLI verification scripts take the unpacked split-image package, not the standalone HTML. ESP32 flashing and printer recovery should not be inferred from host-only tests.

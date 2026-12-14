# Browser setup dependencies

- Espressif [esptool-js 0.5.7](https://github.com/espressif/esptool-js), Apache-2.0. The unmodified npm bundle is served locally as `esptool-0.5.7.mjs`; the upstream license is beside it. The npm tarball SHA-256 is `fe400625bc1c4eb5e1d7c8d630ee52548af2e22fa2db349b5783e87375bdb629` and the unmodified bundle SHA-256 is `a2bc5bcbb3811e48781de165f2267f9c9c51e63fac7e8866765745e8a197cec0`.
- The bundle includes pako 2.1.0, MIT/Zlib, with its original visible license notice.
- Run `node smoke-test.mjs "$PWD"` from here to verify firmware digests and exercise Wi-Fi provision and status against a mock serial port. This does not flash hardware.

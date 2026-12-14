# Review and verification

- Reviewed the ESP32-S3 sketch, USB-selection helpers, USB host integration, Wi-Fi onboarding and provisioning script. The vendor USB host implementation is a pinned third-party dependency; the review covers how the bridge calls it, not a full audit of the library or ESP32 platform.
- Rebuilt the 16 MB bridge with Arduino CLI 1.3.1 / Arduino ESP32 3.3.10. Checked ESP32-S3 image header, application checksum, merged offsets and SHA-256. USB Diagnostics 0.1.1 was tested on an actual board and the C10 was enumerated. No physical network print has been reproduced.
- Unit coverage: observed USB identity and near-miss identities, interface class/protocol/alternate, bulk-endpoint direction and type, job-size bounds and wraparound in idle timers.
- The print relay is deliberately raw, unauthenticated, and for trusted LAN use only. The client provisioner does not pass a password on its command line; physical serial and flash access can still reveal credentials. Bonjour is discovery, not authentication.
- Before removing the beta label, test binding, repeated cold boots, network discovery or manual IP, and actual printer output from Preview. Then test USB disconnect mid-job and reconnect while watching for duplicate or partial labels. Not advertising AirPrint does not establish that macOS will accept the driver over a network queue.
- No private logs, MAC addresses, SSIDs, board dumps, or user data are included.

## Guided browser setup

The serial wizard checks the SHA-256 of the bundled firmware and confirms ESP32-S3 and 16 MiB flash before writing. It writes only the selected image at offset 0, with erase-all disabled, then compares the device's flash MD5. Wi-Fi setup runs over Web Serial and verifies that the bridge replies before sending the network name and password. The page self-hosts its pinned esptool-js bundle and contains no analytics, remote scripts, or credential storage. If Chrome or Edge doesn't offer the board, use the Terminal steps; browser flashing and a physical network print still need real hardware testing.

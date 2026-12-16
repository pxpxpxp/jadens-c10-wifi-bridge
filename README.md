# JADENS C10 Wi-Fi Bridge

Add local-network printing to a JADENS C10 through a Freenove **FNK0085B ESP32-S3 with 16 MB flash**, without a Raspberry Pi or vendor mobile app.

## AirPrint 1.0: browser setup

**[Open the AirPrint flasher](https://pxpxpxp.github.io/jadens-c10-wifi-bridge/airprint/)** in desktop Chrome or Edge. You can also download the standalone HTML from the [project site](https://pxpxpxp.github.io/jadens-c10-wifi-bridge/#install) and open it directly. No Terminal or Python is needed.

Connect the Mac to **USB-UART** and the powered C10 to **USB/OTG**. Select AirPrint 1.0, flash, reset the Freenove, then enter your trusted 2.4 GHz Wi-Fi details in the same wizard. Start with one sample 4×6 label. The browser sends credentials over USB, never to the site. Only the Freenove is flashed.

1.0 adds a C10-shaped icon and removes the suffix from the advertised printer name. The owner reported AirPrint 0.2.2 working on one physical setup. The 1.0 firmware build, raster and IPP host tests (including serving the exact icon), and simulated Chromium setup passed. Print-dialog icon display and cold-boot recovery still need physical verification. [AirPrint source](AirPrint/upstream/) · [Review and tests](AirPrint/REVIEW.md).

AirPrint replaces the raw TCP 9100 service while installed. On a Mac add **JADENS C10 AirPrint** as a new AirPrint queue. Preserve the old Mac-driver queue for fallback. The same flasher offers a separate **Wi-Fi Bridge 0.1.2** rollback; the original installer and guide remain below. Neither mode authenticates clients, so use a trusted LAN and never forward print ports to the internet.

[1.0 release notes](AirPrint/CHANGES.md) · [Firmware and source ZIP](https://pxpxpxp.github.io/jadens-c10-wifi-bridge/downloads/JADENS-C10-AirPrint-1.0.zip) · [Previous AirPrint 0.2.2 flasher](https://pxpxpxp.github.io/jadens-c10-wifi-bridge/airprint/0.2.2.html)

## Original Wi-Fi Bridge 0.1.2

The sections below describe the original raw Wi-Fi bridge, not AirPrint 1.0. Croplet is optional. On the original hardware, USB identification was verified; raw-bridge physical network printing was not independently verified.

## What you need

- JADENS C10, its own power supply, and its existing USB printer cable.
- Freenove **FNK0085B ESP32-S3**, **16 MB flash**. The included images are not for the 8 MB edition or for the printer itself.
- A Mac-to-board USB **data** cable, plus a USB-C OTG adapter (USB-C male to USB-A female) for the printer cable.
- Trusted 2.4 GHz Wi-Fi, with the Mac on the same LAN; C10/BY-C10 macOS driver. See [JADENS C10 downloads](https://jadens.com/pages/c10-download-and-video).
- Python 3 for serial setup, and esptool 5.3.0 for flashing.

## How it works

```text
Preview / Croplet → C10 driver → Wi-Fi / TCP 9100
                                      ↓
                               Freenove FNK0085B
                                      ↓
                               USB bulk OUT → C10
```

The bridge forwards printer-ready bytes to the C10's USB Printer Class interface. It advertises a Bonjour **_pdl-datastream._tcp** service only when Wi-Fi is up and the printer is bound. It does not translate PDF, provide AirPrint or IPP, or upload jobs to a cloud service. The Mac's driver must generate a format the printer understands.

**What happened on the bench:** USB Diagnostics 0.1.1 booted on the 16 MB FNK0085B. The connected C10 reported VID:PID **`353d:124d`**, product string **`Printer`**, interface **`07/01/02`**, and bulk OUT endpoint **`0x02`**. The original Wi-Fi build expected the name to contain C10. Beta **0.1.2** adds a match for that exact observed identity while still requiring a standard printer interface and bulk OUT. Tests cover that match and reject other generic `Printer` identities. The firmware has not yet been confirmed to bind and print on that physical C10.

## Guided setup

On desktop Chrome or Edge, open the **Guided setup** page on GitHub Pages. It walks you through selecting the right firmware, confirming the ESP32-S3 and 16 MB flash, installing over USB, and entering Wi-Fi details. The page sends credentials directly to the board over USB. It does not send them to a website or store them in the browser. This beta interface is tested with simulated serial responses; real USB flashing through the browser is not yet verified.

If you're using these files before Pages is deployed, run `python3 serve_setup.py` from the extracted project folder. Open `http://127.0.0.1:8765/setup/` in Chrome or Edge. The server listens only on your Mac. Press Ctrl+C to stop it. Safari is not supported by this setup; the Terminal route below is still available.

## Terminal install and test

1. Start with [USB Diagnostics 0.1.1](docs/downloads/C10-Freenove-FNK0085B-16MB-Beta-0.1.1.zip) if you haven't identified your printer. With the Mac on the board's **USB-UART** connection and the powered printer on **USB/OTG**, look for the printer descriptor above in a 115200 baud serial monitor. See [Freenove's port guide](https://docs.freenove.com/projects/fnk0085/en/latest/fnk0085/codes/C/35_USB.html).
2. Download and unzip [Wi-Fi Bridge 0.1.2](docs/downloads/C10-Freenove-FNK0085B-16MB-WiFi-Beta-0.1.2.zip). Open Terminal in the extracted folder, install the tools below, and set `PORT` to the serial device that appears when you plug in the board.
3. Read the flash ID and confirm **ESP32-S3 / 16 MB**. The flash step replaces the board firmware. An optional factory backup command is in the [full flashing guide](docs/FIRMWARE.md).

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install esptool==5.3.0 pyserial==3.5
python -m serial.tools.list_ports -v
PORT=/dev/cu.REPLACE_WITH_YOUR_PORT
python -m esptool --chip esp32s3 --port "$PORT" flash-id
```

4. If the board matches, flash the merged image at `0x0` and provision Wi-Fi:

```sh
shasum -a 256 -c SHA256SUMS.txt && python -m esptool --chip esp32s3 --port "$PORT" --baud 115200 write-flash 0x0 C10-WiFi-Bridge-FNK0085B.bin
python setup-wifi.py "$PORT"
```

   Close any serial monitor before flashing or provisioning. Enter Wi-Fi details in Terminal only. If the port changes, update `PORT`. Verify `C10 printer interface ready.` and `Wi-Fi address:` in the serial log.
5. Add **JADENS C10** in **System Settings → Printers & Scanners**, using the C10/BY-C10 driver. If discovery doesn't show the printer, try **HP Jetdirect – Socket** at the logged IP with the same driver. Print a single 4×6 label from **Preview** at actual size before testing other apps. A finished USB transfer is not confirmation that paper came out.

## Security and limitations

- TCP 9100 does not authenticate clients. Use a trusted LAN; never port-forward it to the internet.
- Wi-Fi credentials stay on the board and are not echoed by the setup script. They are stored in ordinary flash, not encrypted by this firmware. Use the serial `forget` command before passing the board to someone else. Keep factory backups private.
- One connection at a time, max 16 MiB per connection. Interrupted transfers aren't retried by the bridge; clear duplicate queue entries before retrying. USB reconnect after an interrupted job must still be confirmed on hardware.
- USB binding, Bonjour discovery, driver compatibility over the network, and physical output are separate checks. USB enumeration alone doesn't establish any of those downstream results.

## Source and tests

`Source/C10Bridge/` contains the firmware and selection rules. `setup-wifi.py` is the serial provisioner. `Source/EspUsbHost/` is vendored at the pinned revision in its directory and retains its original license. See [build instructions](Source/BUILD.txt) and [code review and verification notes](REVIEW.md).

```sh
c++ -std=c++17 -Wall -Wextra -Werror -pedantic Source/tests/policy.cpp -o /tmp/c10-policy-test
/tmp/c10-policy-test
```

Unofficial project; not affiliated with JADENS, Beeprt, or Freenove.

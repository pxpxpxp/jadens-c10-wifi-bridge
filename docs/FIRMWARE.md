# Freenove FNK0085B • JADENS C10 Wi-Fi Print Bridge
## Beta 0.1.2 — compiled, not yet hardware-validated
This uses a dedicated **Freenove ESP32-S3-WROOM FNK0085B, 16 MB flash** as a raw USB-to-Wi-Fi relay for the JADENS/Beeprt C10. The printer should be available even with Croplet closed. There is no cloud service, AirPrint, or JADENS app. The Mac still needs a C10 printer driver that works with an HP JetDirect socket. This is **not** a standalone PDF renderer.

### Connect the hardware
- Use a USB data cable from your Mac to the Freenove port marked **USB-UART** for flashing, serial logs and configuration.
- Plug a **USB-C male to USB-A female data/OTG adapter** into the Freenove port marked **USB/OTG**. Connect the printer’s existing USB cable to it. Keep the C10 connected to its own power supply.
- For normal use, the **USB-UART** port can be plugged into a 5 V USB supply instead of the Mac.
- Do not use these images on an Arduino Nano or a different ESP32 board.

If version 0.1.1 USB Diagnostics already reported `353d:124d`, `07/01/02`, and bulk OUT endpoint `02`, skip directly to the Wi-Fi bridge below.

### First boot: check the USB device without sending a print job
Download the ZIP on the Mac, unzip it, then open Terminal in the unzipped folder. Install Espressif's flasher locally and check which serial device appears:

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install esptool==5.3.0 pyserial==3.5
python -m serial.tools.list_ports
shasum -a 256 -c SHA256SUMS.txt
```

Set `PORT` below to the actual USB-UART device. Confirm only the Freenove is connected before flashing. Close any existing serial monitor. This overwrites the Freenove board’s firmware, not the printer’s firmware. After the first command, confirm that the chip is ESP32-S3 and the detected flash size is 16 MB before running the other lines.

```sh
PORT=/dev/cu.usbserial-REPLACE_ME
python -m esptool --chip esp32s3 --port "$PORT" flash-id
python -m esptool --chip esp32s3 --port "$PORT" write-flash 0x0 C10-USB-Diagnostics-FNK0085B.bin
python -m serial.tools.miniterm "$PORT" 115200
```

If you want to keep the factory firmware, back it up **after** checking the flash ID and **before** running the first write command:

```sh
python -m esptool --chip esp32s3 --port "$PORT" read-flash 0x0 0x1000000 FNK0085B-factory-backup.bin
```

Keep that backup private. A GUI flasher should use the ESP32-S3 target, the USB-UART port and address `0x0`; use the merged file as the only input. No separate bootloader or partition images are needed. The included files omit unused padding, but their flash headers are set to 16 MB. Do not select “erase all flash.”

Reconnect the C10's USB cable after opening the monitor. The scanner lists VID/PID, interface class and endpoints; it does not join Wi-Fi or print. Version 0.1.2 accepts the observed C10 USB identity `353d:124d` with product string `Printer`, as well as the original C10 naming match. Either path still requires a **07/01/01 or 07/01/02** interface with a bulk OUT endpoint. If it reports an unsupported device or interface, keep the log for diagnosis instead of trying random firmware. Press **Control-]** to leave the monitor before flashing.

### Flash the Wi-Fi bridge and provision it
```sh
python -m esptool --chip esp32s3 --port "$PORT" write-flash 0x0 C10-WiFi-Bridge-FNK0085B.bin
python setup-wifi.py "$PORT"
python -m serial.tools.miniterm "$PORT" 115200
```

Use a **2.4 GHz** protected Wi-Fi network on the same LAN as the Mac. The setup script prompts locally and saves credentials on the board; the password is not echoed or sent to any external service. The credentials are stored in ordinary device flash, not hardware-encrypted. Enter `status` followed by a newline in the monitor for current status; `forget` clears the saved credentials. The firmware starts no Wi-Fi setup hotspot, no web panel and no network configuration service. TCP 9100 is unauthenticated: keep it on a trusted LAN and do not forward it to the internet.

### Prove it works from any Mac app
1. With the C10 connected and reported ready, run `dns-sd -B _pdl-datastream._tcp local.` on the Mac and look for **JADENS C10**. Press Control-C to stop. It should withdraw the service when the printer is physically disconnected.
2. Open **System Settings → Printers & Scanners → Add Printer**. Select **JADENS C10** if macOS shows it by name. Under **Use**, select the C10/BY-C10 driver, not Generic PostScript or AirPrint. [JADENS standalone Mac driver](https://jadens.com/pages/c10-download-and-video).
3. First print a single 4×6 sample from **Preview** at **actual size**. Confirm the physical output and barcode quality. Then print the same sample from **Croplet** to the same queue. Neither app is required for the bridge to stay online.
4. If Bonjour shows a service but the Mac does not offer it in Add Printer, try the IP tab with **HP Jetdirect – Socket** and the serial log’s IP address. This isolates the driver and USB transport from discovery; a successful IP add does not pass the discovery milestone.
5. If the serial log says a job was interrupted, clear any queued duplicate, then reconnect the printer USB cable before trying another label. The bridge does not retransmit partial jobs on its own. “USB transfer complete” is not confirmation that paper came out.

If the C10 driver works over direct USB but fails with the IP queue, capture the Mac’s queue error and board log. Do not switch it to a generic driver just to make the job disappear from the queue.

### Build notes
- Build: Arduino CLI 1.3.1, Espressif Arduino core 3.3.10.
- Board profile: `esp32:esp32:esp32s3:FlashSize=16M,USBMode=default,CDCOnBoot=default,PSRAM=disabled`.
- USB dependency: **EspUsbHost 2.11.1** at Git commit `64d4c696645c376534041a188f6c0eeee71078e8`, distributed separately under its original license. See Source/BUILD.txt for the exact commands.
- The firmware is raw TCP 9100 → printer class USB bulk OUT. It publishes `_pdl-datastream._tcp` via Bonjour only if the printer is bound, and does not advertise IPP, AirPrint, or generic PDF capability.
- What was checked: ARM-independent policy tests, both ESP32-S3 firmware builds, image layout and checksums. What remains: version 0.1.2 boot/binding and printing on the physical FNK0085B, macOS discovery UI, vendor driver over the network, label quality and USB reconnect handling.

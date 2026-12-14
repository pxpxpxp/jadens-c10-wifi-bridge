#!/usr/bin/env python3
"""Configure the C10 bridge over USB (Wi-Fi password is never put in argv)."""
import argparse
import getpass
import sys
import time

def encode_field(value, low, high, label):
    data = value.encode("utf-8")
    if not low <= len(data) <= high or any(c < 32 or c == 127 for c in data):
        raise ValueError(f"{label} must be {low}–{high} UTF-8 bytes with no control characters")
    return data

def wait_for(port, wanted, seconds=5):
    deadline = time.monotonic()+seconds
    while time.monotonic()<deadline:
        line = port.readline().decode("utf-8", errors="replace").strip()
        if "Invalid SSID" in line or "Could not save" in line or "Expected an" in line:
            raise RuntimeError(line)
        if wanted in line:
            return
    raise RuntimeError("No matching response. Check the flash image, UART port and close other serial monitors.")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("port", help="Freenove USB-UART device path from /dev/cu.*")
    args = p.parse_args()
    try:
        import serial
        ssid = encode_field(input("2.4 GHz Wi-Fi name: "), 1, 32, "SSID")
        password = encode_field(getpass.getpass("Wi-Fi password: "), 8, 63, "Password")
        with serial.Serial(args.port,115200,timeout=0.25) as port:
            port.dtr = False
            port.rts = False
            time.sleep(1)
            port.reset_input_buffer()
            port.write(b"\nstatus\n")
            wait_for(port, "(bridge)")
            port.write(b"ssid " + ssid + b"\n")
            wait_for(port, "SSID staged")
            port.write(b"pass " + password + b"\n")
            wait_for(port, "Wi-Fi settings saved.")
        print("Saved on the board. It will reboot and join Wi-Fi.")
        return 0
    except (ValueError, RuntimeError, OSError, ImportError) as e:
        print(f"Setup failed: {e}",file=sys.stderr)
        return 1

if __name__ == "__main__":
    raise SystemExit(main())

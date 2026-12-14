#!/usr/bin/env python3
"""Supply the two initial passphrases to a freshly flashed device over UART."""
import argparse
import getpass
import re
import time
import warnings

import serial

PASS = re.compile(r"[!-~]{16,63}")


def passphrase(label):
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        value = getpass.getpass(label + ": ")
        if not PASS.fullmatch(value):
            raise ValueError("Use 16 to 63 visible ASCII characters without spaces")
        if value != getpass.getpass("Repeat " + label.lower() + ": "):
            raise ValueError("Passphrases differ")
        return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Serial port, preferably a stable /dev/serial/by-id path")
    args = parser.parse_args()
    ap = passphrase("Setup Wi-Fi passphrase")
    admin = passphrase("Web admin passphrase")
    if ap == admin:
        parser.error("Use a different passphrase for Wi-Fi and web administration")
    port = serial.Serial(port=None, baudrate=115200, write_timeout=3)
    port.dtr = False
    port.rts = False
    port.port = args.port
    with port:
        time.sleep(2)
        port.write((ap + " " + admin + "\n").encode("ascii"))
        port.flush()
    print("Setup data sent. Look for OpenScaleBridge-* in the Wi-Fi network list.")


if __name__ == "__main__":
    main()

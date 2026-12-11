#!/usr/bin/env python3
"""Upload a firmware image to HackerLink over its access point.

The board has to be sitting on the OTA page (About > long press OK) before this
runs. Join its access point first: the SSID and password are on the Access Point
page, and the network it hands out puts this computer on 192.168.4.2.

    python3 ota_upload.py build/HackerLink.ino.bin
    python3 ota_upload.py --host 192.168.4.1 --port 8080 firmware.bin

Progress is printed as a bar with a percentage, the same figures the board shows
on its own panel. Standard library only, no pip install.
"""

import argparse
import http.client
import mimetypes
import os
import sys
import time

CHUNK = 4096
BAR_WIDTH = 32


def draw_progress(sent, total, started):
    ratio = sent / total if total else 0.0
    filled = int(ratio * BAR_WIDTH)
    bar = "#" * filled + "-" * (BAR_WIDTH - filled)
    elapsed = time.time() - started
    speed = sent / elapsed / 1024.0 if elapsed > 0 else 0.0
    sys.stdout.write(
        "\r[{}] {:5.1f}%  {:6.1f}/{:6.1f} KB  {:5.1f} KB/s".format(
            bar, ratio * 100.0, sent / 1024.0, total / 1024.0, speed
        )
    )
    sys.stdout.flush()


def upload(path, host, port, timeout):
    with open(path, "rb") as handle:
        image = handle.read()

    boundary = "----HackerLinkBoundary7M4"
    ctype = mimetypes.guess_type(path)[0] or "application/octet-stream"

    head = (
        "--{b}\r\n"
        'Content-Disposition: form-data; name="firmware"; filename="{n}"\r\n'
        "Content-Type: {t}\r\n\r\n"
    ).format(b=boundary, n=os.path.basename(path), t=ctype).encode()

    tail = ("\r\n--{}--\r\n".format(boundary)).encode()

    body = head + image + tail
    total = len(body)

    conn = http.client.HTTPConnection(host, port, timeout=timeout)
    conn.putrequest("POST", "/update")
    conn.putheader("Content-Type",
                   "multipart/form-data; boundary={}".format(boundary))
    conn.putheader("Content-Length", str(total))
    conn.putheader("Connection", "close")
    conn.endheaders()

    sent = 0
    started = time.time()

    for offset in range(0, total, CHUNK):
        chunk = body[offset:offset + CHUNK]
        conn.send(chunk)
        sent += len(chunk)
        draw_progress(sent, total, started)

    response = conn.getresponse()
    payload = response.read().decode(errors="replace")
    conn.close()

    sys.stdout.write("\n")

    if response.status == 200:
        print("OK: the board is rebooting into the new image")
        return 0

    print("FAILED: HTTP {} {}".format(response.status, response.reason))
    if payload:
        print(payload.strip())
    return 1


def main():
    parser = argparse.ArgumentParser(
        description="Upload a .bin firmware image to HackerLink over its AP")
    parser.add_argument("image", help="path to the compiled .bin")
    parser.add_argument("--host", default="192.168.4.1",
                        help="board address (default 192.168.4.1)")
    parser.add_argument("--port", type=int, default=8080,
                        help="OTA port (default 8080)")
    parser.add_argument("--timeout", type=float, default=120.0,
                        help="socket timeout in seconds (default 120)")
    args = parser.parse_args()

    if not os.path.isfile(args.image):
        print("no such file: {}".format(args.image))
        return 2

    size = os.path.getsize(args.image)
    print("image  {}  ({:.1f} KB)".format(args.image, size / 1024.0))
    print("target http://{}:{}/update".format(args.host, args.port))

    return upload(args.image, args.host, args.port, args.timeout)


if __name__ == "__main__":
    sys.exit(main())
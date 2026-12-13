#!/usr/bin/env python3
"""Build a HackerLink declarative plugin package (.hlp).

Package layout, little endian:

    offset  size  content
    0       4     "HLPK"
    4       2     format, currently 1
    6       2     header length, currently 48
    8       4     payload length
    12      32    SHA-256 of the payload
    44      4     reserved (zero)
    48      ...   UTF-8 manifest

The manifest is one key=value per line:

    id=hello.world
    title=Hello World
    version=1
    kind=detail
    line=First line
    line=Second line

Usage:
    python3 tools/hlpkg.py tools/example_plugin.txt build/hello.hlp
"""

import hashlib
import struct
import sys
from pathlib import Path

MAGIC = b"HLPK"
FORMAT = 1
HEADER_LEN = 48
MAX_PAYLOAD = 4096


def build(manifest: bytes) -> bytes:
    if not manifest:
        raise ValueError("manifest is empty")
    if len(manifest) > MAX_PAYLOAD:
        raise ValueError(f"manifest is {len(manifest)} bytes, max {MAX_PAYLOAD}")

    digest = hashlib.sha256(manifest).digest()

    header = (
        MAGIC
        + struct.pack("<HH", FORMAT, HEADER_LEN)
        + struct.pack("<I", len(manifest))
        + digest
        + b"\0" * 4
    )

    assert len(header) == HEADER_LEN

    return header + manifest


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__.strip())
        return 2

    src = Path(sys.argv[1])
    dst = Path(sys.argv[2])

    manifest = src.read_bytes()

    try:
        package = build(manifest)
    except ValueError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(package)

    print(f"wrote {dst} ({len(package)} bytes, payload {len(manifest)})")
    print(f"sha256 {hashlib.sha256(manifest).hexdigest()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

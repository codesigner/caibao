"""Measure a merged 16 MiB S3 image against the original dual-OTA layout."""
import hashlib
import struct
import sys
from pathlib import Path
from zipfile import ZipFile


def check(condition, message):
    if not condition:
        raise ValueError(message)


def inspect(data):
    partitions = {}
    for offset in range(0x8000, 0x9000, 32):
        magic, kind, subtype, start, size, label, _ = struct.unpack_from("<HBBII16sI", data, offset)
        if magic != 0x50AA:
            break
        partitions[label.rstrip(b"\0")] = (kind, subtype, start, size)
    check(partitions.get(b"ota_0") == (0, 16, 0x20000, 0x3F0000), "unexpected ota_0")
    check(partitions.get(b"ota_1") == (0, 17, 0x410000, 0x3F0000), "unexpected ota_1")
    check(partitions.get(b"assets") == (1, 130, 0x800000, 0x800000), "unexpected assets")

    app = data[0x20000:0x410000]
    check(app[0] == 0xE9 and app[23] == 1, "expected ESP image with appended SHA-256")
    pos = 24
    for _ in range(app[1]):
        pos += 8 + struct.unpack_from("<I", app, pos + 4)[0]
    # The checksum byte ends a 16-byte block, followed by the image digest.
    pos = (pos + 16) & ~15
    check(hashlib.sha256(app[:pos]).digest() == app[pos:pos + 32], "app hash mismatch")
    assets = data[0x800000:]
    _, checksum, length = struct.unpack_from("<III", assets)
    check(length + 12 <= len(assets) <= 0x800000, "invalid asset length")
    check(sum(assets[12:12 + length]) & 0xFFFF == checksum, "assets checksum mismatch")
    print(f"app {pos + 32} B, free {len(app) - pos - 32} B")
    print(f"assets {length + 12} B, free {0x800000 - length - 12} B")


if __name__ == "__main__":
    path = Path(sys.argv[1])
    print("input SHA-256", hashlib.sha256(path.read_bytes()).hexdigest())
    if path.suffix == ".zip":
        with ZipFile(path) as archive:
            inspect(archive.read("merged-binary.bin"))
    else:
        inspect(path.read_bytes())

"""Offline verification only. Never connect to a device or write flash."""
import argparse
import hashlib
import struct
from pathlib import Path

from check_image import check, inspect

FLASH_SIZE = 16 * 1024 * 1024


def verify_s3(image):
    check(len(image) >= 24 and image[0] == 0xE9 and image[23] == 1, "invalid ESP header")
    check(image[12:14] == b"\x09\x00", "expected ESP32-S3")
    check(0 < image[1] <= 16, "invalid segment count")
    end = 24
    for _ in range(image[1]):
        check(end + 8 <= len(image), "truncated segment header")
        end += 8 + struct.unpack_from("<I", image, end + 4)[0]
    end = (end + 16) & ~15
    check(end + 32 <= len(image), "truncated ESP image")
    check(hashlib.sha256(image[:end]).digest() == image[end:end + 32], "ESP digest mismatch")


def verify_build(data):
    check(0x80000C <= len(data) <= FLASH_SIZE, "invalid merged image size")
    verify_s3(data[:0x8000])
    app = data[0x20000:0x410000]
    verify_s3(app)
    table = data[0x8000:0x9000]
    for offset in range(0, len(table), 32):
        if table[offset:offset + 2] == b"\xeb\xeb":
            digest = hashlib.md5(table[:offset], usedforsecurity=False).digest()
            check(table[offset + 16:offset + 32] == digest, "partition table digest mismatch")
            break
    else:
        raise ValueError("missing partition table digest")
    inspect(data)
    for marker in ("waveshare/esp32-s3-touch-amoled-2.16", "self.wake_word.set",
                   "self.desktop.open", "self.hanzi.show", "self.alarm.set",
                   "self.focus.start", "self.weather.get", "Caibao skipped automatic"):
        check(marker.encode() in app, f"missing Caibao build marker: {marker}")
    check(b"mn7_cn" in data[0x800000:], "missing Mandarin MultiNet resource")
    print("Caibao image SHA-256", hashlib.sha256(data).hexdigest())


def verify_backup(first, second):
    check(not first.samefile(second), "provide two independent flash reads")
    for path in (first, second):
        check(path.stat().st_size == FLASH_SIZE, "backup must be exactly 16 MiB")
    data = first.read_bytes()
    check(data == second.read_bytes(), "flash reads differ")
    check(data.count(data[:1]) != FLASH_SIZE, "blank flash read")
    verify_s3(data[:0x8000])
    print("Matching flash reads SHA-256", hashlib.sha256(data).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--backup", nargs=2, type=Path, metavar=("FIRST", "SECOND"))
    args = parser.parse_args()
    try:
        verify_build(args.image.read_bytes())
        if args.backup:
            verify_backup(*args.backup)
        else:
            print("Original device backup NOT checked")
    except (OSError, ValueError) as exc:
        parser.exit(1, f"Preflight failed: {exc}\n")

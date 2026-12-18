import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from preflight import FLASH_SIZE, verify_backup, verify_build


class PreflightTest(unittest.TestCase):
    """Run after the 2.16 build, using copies in memory and an isolated temp directory."""

    @classmethod
    def setUpClass(cls):
        image = Path(__file__).resolve().parents[2] / "build/merged-binary.bin"
        if not image.exists():
            raise unittest.SkipTest("build the Caibao 2.16 image first")
        cls.image = image.read_bytes()

    def test_image(self):
        verify_build(self.image)
        for offset in (12, 256, 0x8003, 0x20100, 0x800100):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                damaged = bytearray(self.image)
                damaged[offset] ^= 1
                verify_build(damaged)

    def test_two_reads(self):
        with tempfile.TemporaryDirectory() as tmp:
            first, second = Path(tmp) / "first", Path(tmp) / "second"
            first.write_bytes(self.image.ljust(FLASH_SIZE, b"\xff"))
            with self.assertRaisesRegex(ValueError, "independent"):
                verify_backup(first, first)
            second.write_bytes(self.image[:4096])
            with self.assertRaisesRegex(ValueError, "16 MiB"):
                verify_backup(first, second)
            second.write_bytes(first.read_bytes())
            verify_backup(first, second)
            with second.open("r+b") as output:
                output.write(b"\0")
            with self.assertRaisesRegex(ValueError, "differ"):
                verify_backup(first, second)


if __name__ == "__main__":
    unittest.main()

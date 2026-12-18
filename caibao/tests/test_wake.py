"""Host checks for the Caibao configuration and production command transaction."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
WORDS = ROOT / "caibao/audio"
sys.path.insert(0, str(ROOT / "scripts"))
import build
import build_default_assets as assets


class WakeTests(unittest.TestCase):
    def test_packaging(self):
        _, opts, symbols = build._wake_word_sdkconfig_options("caibao", "esp32s3")
        config = build._merge_sdkconfig_options([], opts)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "sdkconfig"
            path.write_text("\n".join(config) + "\n")
            for symbol in symbols:
                self.assertIn(symbol + "=y", config)
            self.assertNotIn("CONFIG_USE_AFE_WAKE_WORD=y", config)
            self.assertEqual(assets.read_multinet_from_sdkconfig(path), ["mn7_cn", "fst"])
            self.assertEqual(assets.read_custom_wake_word_from_sdkconfig(path), {
                "wake_word": "cai bao", "display": "菜包", "threshold": 0.2,
            })
        with self.assertRaises(ValueError):
            build._wake_word_sdkconfig_options("caibao", "esp32c6")

    def test_update(self):
        # Compile the same methods that run on the device, with host fakes for ESP-SR and NVS.
        with tempfile.TemporaryDirectory() as folder:
            stubs = Path(folder)
            (stubs / "wake_words").mkdir()
            for header in ("wake_words/custom_wake_word.h", "settings.h", "esp_log.h",
                           "esp_mn_speech_commands.h", "nvs.h"):
                (stubs / header).touch()
            exe = stubs / "wake"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", "-I", str(stubs), "-I", str(WORDS),
                            str(Path(__file__).with_name("wake_host.cc")), "-o", str(exe)],
                           check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    unittest.main()

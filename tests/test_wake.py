"""Host checks for the Caibao configuration and production command transaction."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
WORDS = ROOT / "firmware/main/audio/wake_words"
sys.path.insert(0, str(ROOT / "firmware/scripts"))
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
        source = (WORDS / "custom_wake_word.cc").read_text()
        methods = source[source.index("bool CustomWakeWord::InstallCommands()"):
                         source.index("void CustomWakeWord::OnWakeWordDetected")]
        restore = source[source.index('    if (language_ == "cn"'):
                         source.index("    multinet_->print_active_speech_commands")]
        program = (ROOT / "tests/wake_host.cc.in").read_text()
        program = program.replace("// METHODS", methods).replace("// RESTORE", restore)
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / "wake"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", "-I", str(WORDS), "-x", "c++", "-", "-o", str(exe)],
                           input=program, text=True, check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    unittest.main()

import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(__file__))
import make_manifest as mm  # noqa: E402


class ManifestTest(unittest.TestCase):
    def test_parts_never_touch_littlefs(self):
        for _, offset in mm.PARTS:
            self.assertLess(offset, mm.LITTLEFS_OFFSET)

    def test_rejects_part_over_littlefs(self):
        with self.assertRaises(ValueError):
            mm.check_parts([("x.bin", 0x10000), ("evil.bin", 0x310000)])

    def test_manifest_content(self):
        m = mm.build_manifest("0.1.0")
        self.assertEqual(m["builds"][0]["chipFamily"], "ESP32-S3")
        offsets = [p["offset"] for p in m["builds"][0]["parts"]]
        self.assertEqual(offsets, [0x0, 0x8000, 0x10000])
        self.assertTrue(m["new_install_prompt_erase"])  # sin esto ESP Web Tools borra todo el chip

    def test_write_dist_copies_and_writes_manifest(self):
        with tempfile.TemporaryDirectory() as build, tempfile.TemporaryDirectory() as out:
            for name, _ in mm.PARTS:
                with open(os.path.join(build, name), "wb") as f:
                    f.write(b"\x00" * 16)
            mm.write_dist(build, out, "0.1.0")
            for name, _ in mm.PARTS:
                self.assertTrue(os.path.exists(os.path.join(out, name)))
            with open(os.path.join(out, "manifest.json"), encoding="utf-8") as f:
                self.assertEqual(json.load(f)["version"], "0.1.0")

    def test_write_dist_fails_if_binary_missing(self):
        with tempfile.TemporaryDirectory() as build, tempfile.TemporaryDirectory() as out:
            with self.assertRaises(FileNotFoundError):
                mm.write_dist(build, out, "0.1.0")


if __name__ == "__main__":
    unittest.main()

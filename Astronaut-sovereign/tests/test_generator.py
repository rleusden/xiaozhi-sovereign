#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import gen_character as gen  # noqa: E402
from PIL import Image  # noqa: E402


class Generator(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name) / "pack"
        shutil.copytree(ROOT / "assets/characters/placeholder", self.dir)
        self.cfg = json.loads((self.dir / "character.json").read_text(encoding="utf-8"))

    def tearDown(self):
        self.tmp.cleanup()

    def run_with(self):
        (self.dir / "character.json").write_text(json.dumps(self.cfg), encoding="utf-8")
        return gen.generate(self.dir)

    def test_compiles_as_c(self):
        self.cfg["name"] = 'Zoë "??/ \\'
        out = Path(self.tmp.name) / "data.c"
        out.write_text(self.run_with(), encoding="utf-8")
        subprocess.run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "app/include"), "-c",
                        str(out), "-o", str(out.with_suffix(".o"))], check=True)

    def test_order_matches_c_enums(self):
        text = (ROOT / "app/include/astro_types.h").read_text()
        for prefix, names in (("ASTRO_STATE_", gen.STATES), ("ASTRO_SOUND_", gen.SOUNDS)):
            at = [text.index(prefix + n.upper()) for n in names]
            self.assertEqual(at, sorted(at))
            self.assertEqual(text.count("    " + prefix), len(names) + 1)

    def test_rgb565(self):
        self.assertEqual(gen.rgb565(Image.new("RGB", (240, 240), (255, 0, 0)))[:2], b"\x00\xf8")
        self.assertEqual(gen.rgb565(Image.new("RGB", (240, 240), (0, 0, 255)))[:2], b"\x1f\x00")
        self.assertEqual(len(gen.rgb565(Image.new("RGB", (300, 500)))), 240 * 240 * 2)

    def test_rejects(self):
        def bad(change):
            self.tearDown()
            self.setUp()
            change(self.cfg)
            with self.assertRaises(gen.CharacterError):
                self.run_with()
        bad(lambda c: c.update(id="Bad Name"))
        bad(lambda c: c.update(default_volume=101))
        bad(lambda c: c.update(portrait="../../secret.png"))
        bad(lambda c: c["states"].pop("speak"))
        bad(lambda c: c["states"]["idle"].update(face=6))
        bad(lambda c: c["states"]["idle"].update(ring="blue"))
        bad(lambda c: c["sounds"].update(startup="portrait.png"))
        bad(lambda c: c["sounds"].update(hello="online.mp3"))

    def test_portrait_and_sounds_are_optional(self):
        self.cfg.pop("portrait")
        self.cfg["sounds"] = {}
        self.assertIn(".portrait = NULL", self.run_with())


if __name__ == "__main__":
    unittest.main()

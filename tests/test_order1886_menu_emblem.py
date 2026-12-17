"""F1 header emblem (v0.2.78.1): cut from the player's own game files, never shipped.

The launcher crops the emblem from the game's sce_sys/icon0.png (gold artwork on black above the
title lettering) into the state folder as menu_emblem.png, with black turned into transparency,
and passes it to the runtime as ORDER1886_MENU_EMBLEM. When the crop cannot be made the file is
absent and the menu header falls back to text.
"""
from pathlib import Path
import tempfile
import unittest

from PIL import Image, ImageDraw

import order1886

ROOT = Path(__file__).resolve().parents[1]


def icon_with_emblem():
    """A stand-in icon0: a gold blob (the emblem) above two bars (the title lettering)."""
    image = Image.new('RGB', (512, 512), (0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.ellipse((190, 100, 320, 250), fill=(200, 160, 90))
    draw.rectangle((40, 280, 470, 320), fill=(200, 160, 90))
    draw.rectangle((150, 360, 360, 390), fill=(200, 160, 90))
    return image


class MenuEmblemTests(unittest.TestCase):
    def test_crops_the_top_artwork_with_transparent_background(self):
        with tempfile.TemporaryDirectory() as tmp:
            icon, out = Path(tmp) / 'icon0.png', Path(tmp) / 'menu_emblem.png'
            icon_with_emblem().save(icon)
            self.assertTrue(order1886.extract_menu_emblem(icon, out))
            with Image.open(out) as emblem:
                self.assertEqual(emblem.mode, 'RGBA')
                width, height = emblem.size
                # The blob is 131 x 151; a few pixels of margin, none of the lettering.
                self.assertTrue(131 <= width <= 145 and 151 <= height <= 165, emblem.size)
                self.assertEqual(emblem.getpixel((0, 0))[3], 0)  # black became transparent
                centre = emblem.getpixel((width // 2, height // 2))
                self.assertEqual(centre[3], 255)
                self.assertEqual(centre[:3], (200, 160, 90))  # colour kept

    def test_no_artwork_removes_a_stale_emblem(self):
        with tempfile.TemporaryDirectory() as tmp:
            icon, out = Path(tmp) / 'icon0.png', Path(tmp) / 'menu_emblem.png'
            Image.new('RGB', (512, 512)).save(icon)
            out.write_bytes(b'stale')
            self.assertFalse(order1886.extract_menu_emblem(icon, out))
            self.assertFalse(out.exists())

    def test_missing_icon_is_not_an_error(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertFalse(order1886.extract_menu_emblem(Path(tmp) / 'none.png', Path(tmp) / 'e.png'))

    def test_runtime_gets_the_emblem_only_when_present(self):
        with tempfile.TemporaryDirectory() as state:
            user = Path(state)
            env = order1886.runtime_environment(ROOT / 'out' / 'runtime.exe', user, {}, {})
            self.assertNotIn('ORDER1886_MENU_EMBLEM', env)
            (user / 'menu_emblem.png').write_bytes(b'x')
            env = order1886.runtime_environment(ROOT / 'out' / 'runtime.exe', user, {}, {})
            self.assertEqual(env['ORDER1886_MENU_EMBLEM'], str((user / 'menu_emblem.png').resolve()))


if __name__ == '__main__':
    unittest.main()

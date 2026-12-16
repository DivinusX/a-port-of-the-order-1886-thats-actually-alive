"""WP-02C: the launcher's Graphics > Framing preview.

The pictures must honestly show the two framings (the preview is how a player chooses): the
Original picture keeps the game's black bars around an exact 2.40:1 band, the Vert+ picture fills
the 16:9 frame, both cover the same horizontal view (the same crop of one scene). Every string the
preview can show must be catalogued in every language (the authentic launcher, unlike the retired
src/ UI, is not scanned by test_order1886_ui_catalog).
"""
from pathlib import Path
import re
import unittest

from PIL import Image

from launcher import order1886_lang as lang

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'launcher-go/order1886-frontend/assets'
SCRIPT = ASSETS / 'launcher.js'


def lit_rows(image):
    """Rows whose mean luminance is above the black of the game's bars."""
    grey = image.convert('L')
    width, height = grey.size
    data = grey.tobytes()
    return [y for y in range(height) if sum(data[y * width:(y + 1) * width]) / width > 4]


class FramingPreviewTests(unittest.TestCase):
    def test_pictures_show_the_two_framings_at_16_9(self):
        original = Image.open(ASSETS / 'framing-original.jpg')
        vertplus = Image.open(ASSETS / 'framing-vertplus.jpg')
        self.assertEqual(original.size, (960, 540))
        self.assertEqual(vertplus.size, (960, 540))
        band = lit_rows(original)
        self.assertAlmostEqual(960 / len(band), 2.40, delta=0.03)
        self.assertEqual(band, list(range(band[0], band[0] + len(band))), 'one contiguous band')
        self.assertAlmostEqual(band[0], 540 - band[-1] - 1, delta=2, msg='bars above and below are equal')
        self.assertGreaterEqual(len(lit_rows(vertplus)), 538, 'Vert+ fills the frame')

    def test_pictures_stay_small_static_assets(self):
        for name in ('framing-original.jpg', 'framing-vertplus.jpg'):
            with self.subTest(name=name):
                self.assertLess((ASSETS / name).stat().st_size, 120_000)

    def test_preview_strings_are_catalogued_in_every_language(self):
        script = SCRIPT.read_text(encoding='utf-8')
        start = script.index('// WP-02C: framing preview')
        end = script.index('function sectionBlock')
        block = script[start:end]
        wanted = set(re.findall(r'\bt\("((?:[^"\\]|\\.)*)"\)', block))
        wanted |= set(re.findall(r'(?:label|ratio): "([^"]+)"', block))
        self.assertGreaterEqual(len(wanted), 9)
        for locale in lang.LANGUAGES:
            table = lang.table(locale)
            missing = sorted(text for text in wanted if not table.get(text, '').strip())
            self.assertFalse(missing, f'{locale} is missing {missing}')


if __name__ == '__main__':
    unittest.main()

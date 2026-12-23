"""Cut the Sarasa text fonts down to Latin, Greek and symbols, to make the TFT smaller and its upload faster.

The Sarasa fonts came from NSPanel Easy with about 10,000 characters each, Chinese, Korean and more. The panel
shows Dutch and English (and names from Home Assistant), so only these ranges stay. A character a font lacks is
drawn as a space. The icon fonts keep every icon: icons are chosen freely in the profiles.

Run with nxwright installed:  python3 tools/subset_fonts.py hmi/src/nspanel_custom/fonts
"""

import pathlib
import sys

from nxwright.project.zi_font import Glyph, decode_font, encode_font

FONTS = ("Sarasa16", "Sarasa22", "Sarasa26", "Sarasa72")
KEEP = (
    (0x0020, 0x024F),  # Basic Latin, Latin-1, Latin Extended-A and -B
    (0x0370, 0x03FF),  # Greek (µ, Ω)
    (0x2000, 0x2BFF),  # punctuation, currency, letterlike, arrows, maths, shapes, symbols
)


def kept(code: int) -> bool:
    return any(low <= code <= high for low, high in KEEP)


def subset(path: pathlib.Path) -> tuple[int, int]:
    before = path.read_bytes()
    font = decode_font(before)
    glyphs = [
        Glyph(c.code, c.advance, c.left, c.right, tuple(c.coverages()))
        for code, c in sorted(font.characters.items())
        if kept(code)
    ]
    assert glyphs and glyphs[0].code == 0x20, "the space must stay first: the screen draws it for a missing character"
    after = encode_font(font.name, font.encoding, font.height, font.rotation, glyphs, font.smoothed)
    # Self-check: what comes back is exactly the glyphs kept
    again = decode_font(after)
    assert sorted(again.characters) == [g.code for g in glyphs]
    for g in glyphs[:: max(1, len(glyphs) // 20)]:
        assert tuple(again.characters[g.code].coverages()) == g.coverages
    path.write_bytes(after)
    return len(before), len(after)


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[1])
    for name in FONTS:
        old, new = subset(folder / f"{name}.zi")
        print(f"{name}: {old // 1024} KB -> {new // 1024} KB")

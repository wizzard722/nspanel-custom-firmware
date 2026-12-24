#!/usr/bin/env python3
"""Draw the text fonts from Inter (SIL OFL 1.1), the typeface of the mockups, and a few small icons (ADR 0041).

The .zi files are committed, so this runs only when a font changes. It needs nxwright and fonttools, the variable
font from https://github.com/google/fonts/tree/main/ofl/inter, and the icon font of the npm package @mdi/font:

    python3 tools/make_fonts.py "Inter[opsz,wght].ttf" materialdesignicons-webfont.ttf
"""

import pathlib
import subprocess
import sys
import tempfile

import gen_pages
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

FONTS_DIR = pathlib.Path(__file__).resolve().parent.parent / "hmi/src/nspanel_custom/fonts"
TEXT = "20-24f,370-3ff,2000-22ff"  # Latin, Greek (µ, Ω), punctuation, currency, arrows, maths
DIGITS = "20-3a,41-5a,61-7a,b0,2212"  # large numbers: digits, signs, °, and letters for a unit or AM/PM
FONTS = {  # line height in pixels -> (weight, optical size, characters)
    16: (400, 14, TEXT),
    19: (400, 14, TEXT),
    20: (600, 14, TEXT),
    22: (500, 14, TEXT),
    26: (600, 20, TEXT),
    44: (600, 32, DIGITS),
    60: (600, 32, DIGITS),
    110: (600, 32, DIGITS),
}

# Icon fonts: line height -> glyph name -> code point in our icon table (U+E000 + position, see gen_pages.py)
ICONS = {
    16: {"wifi": gen_pages.ICON_WIFI, "wifi-off": gen_pages.ICON_WIFI_OFF, "volume-high": gen_pages.ICON_VOLUME,
         "bluetooth": gen_pages.ICON_BLUETOOTH},
    64: {"music": gen_pages.ICON_MUSIC},
}


def draw(tmp: str, ttf: pathlib.Path, name: str, height: int, characters: str) -> None:
    folder = pathlib.Path(tmp) / f"app-{name}"
    nxwright = [sys.executable, "-m", "nxwright"]
    subprocess.run([*nxwright, "new", folder, "--screen", "NX4832F035", "--encoding", "utf-8"], check=True)
    subprocess.run([*nxwright, "font", folder, ttf, str(height), "--name", name, "--characters", characters],
                   check=True)
    made = folder / "fonts" / f"{name}.zi"
    (FONTS_DIR / made.name).write_bytes(made.read_bytes())
    print(f"{made.name}: {made.stat().st_size // 1024} KB")


def draw_icons(tmp: str, source: str, height: int, icons: dict[str, str]) -> None:
    font = TTFont(source)
    cmap = {ord(char): name for name, char in icons.items()} | {0x20: font.getGlyphOrder()[0]}
    for table in font["cmap"].tables:
        table.cmap = dict(cmap) if table.isUnicode() else {}
    ttf = pathlib.Path(tmp) / f"Icons{height}.ttf"
    font.save(ttf)
    draw(tmp, ttf, f"Icons{height}", height, ",".join(f"{code:x}" for code in sorted(cmap)))


def main(source: str, icons: str) -> None:
    with tempfile.TemporaryDirectory() as tmp:
        for height, (weight, size, characters) in FONTS.items():
            font = instantiateVariableFont(TTFont(source), {"wght": weight, "opsz": size})
            ttf = pathlib.Path(tmp) / f"Inter{height}.ttf"
            font.save(ttf)
            draw(tmp, ttf, f"Inter{height}", height, characters)
        for height, names in ICONS.items():
            draw_icons(tmp, icons, height, names)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])

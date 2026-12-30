#!/usr/bin/env python3
"""Draw the text fonts from Inter (SIL OFL 1.1), the typeface of the mockups, and the small icons (ADR 0041).

The .zi files are committed, so this runs only when a font changes. It needs nxwright and fonttools, the variable
font from https://github.com/google/fonts/tree/main/ofl/inter, the unpacked npm package @mdi/font, and our icon table
(nspanel-easy-integration: custom_components/nspanel_easy/data/icon_names.txt):

    python3 tools/make_fonts.py "Inter[opsz,wght].ttf" node_modules/@mdi/font icon_names.txt
"""

import pathlib
import re
import subprocess
import sys
import tempfile

import gen_pages
import weather_icons
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._g_l_y_f import Glyph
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

# Icon fonts: line height -> code points in our icon table (U+E000 + position, see gen_pages.py); None = every icon,
# because a profile chooses the icons in the top bar freely
ICONS = {16: None, 64: [gen_pages.ICON_MUSIC],
         44: [gen_pages.ICON_MESSAGE, gen_pages.ICON_WARNING, gen_pages.ICON_DOORBELL, gen_pages.ICON_SIREN]}

WEATHER = (48, 96)  # the coloured weather icons


def draw(tmp: str, ttf: pathlib.Path, name: str, height: int, characters: str) -> None:
    folder = pathlib.Path(tmp) / f"app-{name}"
    nxwright = [sys.executable, "-m", "nxwright"]
    subprocess.run([*nxwright, "new", folder, "--screen", "NX4832F035", "--encoding", "utf-8"], check=True)
    subprocess.run([*nxwright, "font", folder, ttf, str(height), "--name", name, "--characters", characters],
                   check=True)
    made = folder / "fonts" / f"{name}.zi"
    (FONTS_DIR / made.name).write_bytes(made.read_bytes())
    print(f"{made.name}: {made.stat().st_size // 1024} KB")


def draw_icons(tmp: str, package: pathlib.Path, table: list[str], height: int, icons: list[str] | None) -> None:
    # The file has no real bounding boxes; made real, they move every icon to the left edge
    font = TTFont(package / "fonts/materialdesignicons-webfont.ttf", recalcBBoxes=False)
    # By code point: a few icons share a glyph, which has the name of only one of them
    codes = dict(re.findall(r'"([\w-]+)": ([0-9A-F]+)', (package / "scss/_variables.scss").read_text(encoding="utf-8")))
    glyphs = font.getBestCmap()
    cmap = {0xE000 + n: glyphs[int(codes[name], 16)] for n, name in enumerate(table)
            if name in codes and (icons is None or chr(0xE000 + n) in icons)}
    # The screen draws the font's first character for one that the font lacks: that must be an empty one
    font["glyf"]["blank"] = Glyph()
    font["hmtx"]["blank"] = (font["head"].unitsPerEm, 0)
    cmap[0x20] = "blank"
    for subtable in font["cmap"].tables:
        subtable.cmap = dict(cmap) if subtable.isUnicode() else {}
    ttf = pathlib.Path(tmp) / f"Icons{height}.ttf"
    font.save(ttf)
    draw(tmp, ttf, f"Icons{height}", height, ",".join(f"{code:x}" for code in sorted(cmap)))


def draw_weather(tmp: str, height: int) -> None:
    """The layers of the coloured weather icons (ADR 0061), each in the same box, so they fit on each other."""
    em, unit = 2400, 100
    empty = TTGlyphPen(None).glyph()
    glyphs, cmap = {".notdef": empty, "blank": empty}, {0x20: "blank"}
    for icon in weather_icons.layers().values():
        for glyph, _color, parts in icon:
            pen = TTGlyphPen(None)
            for shape, x, y, size in parts:
                place = (size * unit, 0, 0, -size * unit, x * unit, em - y * unit)  # a font counts upwards
                parse_path(weather_icons.SHAPES[shape], TransformPen(Cu2QuPen(pen, 1), place))
            name = f"layer{ord(glyph):x}"
            glyphs[name] = pen.glyph()
            cmap[ord(glyph)] = name
    font = FontBuilder(em, isTTF=True)
    font.setupGlyphOrder(list(glyphs))
    font.setupCharacterMap(cmap)
    font.setupGlyf(glyphs)
    font.setupHorizontalMetrics({name: (em, getattr(glyph, "xMin", 0)) for name, glyph in glyphs.items()})
    font.setupHorizontalHeader(ascent=em, descent=0)
    font.setupOS2(sTypoAscender=em, sTypoDescender=0, usWinAscent=em, usWinDescent=0)
    font.setupNameTable({"familyName": "Weather", "styleName": "Regular"})
    font.setupPost()
    ttf = pathlib.Path(tmp) / f"Weather{height}.ttf"
    font.save(ttf)
    draw(tmp, ttf, f"Weather{height}", height, ",".join(f"{code:x}" for code in sorted(cmap)))


def main(source: str, package: str, table: str) -> None:
    with tempfile.TemporaryDirectory() as tmp:
        for height, (weight, size, characters) in FONTS.items():
            font = instantiateVariableFont(TTFont(source), {"wght": weight, "opsz": size})
            ttf = pathlib.Path(tmp) / f"Inter{height}.ttf"
            font.save(ttf)
            draw(tmp, ttf, f"Inter{height}", height, characters)
        names = pathlib.Path(table).read_text(encoding="utf-8").strip().split(",")
        for height, icons in ICONS.items():
            draw_icons(tmp, pathlib.Path(package), names, height, icons)
        for height in WEATHER:
            draw_weather(tmp, height)


if __name__ == "__main__":
    main(*sys.argv[1:4])

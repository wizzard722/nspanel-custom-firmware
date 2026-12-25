"""The coloured weather icons (ADR 0061): simple shapes on top of each other, each in one colour.

A font glyph has one colour, so an icon is drawn as layers: one glyph for each colour, from the back to the front.
The one source for the fonts (make_fonts.py), the firmware's table and layout.json (both gen_pages.py).
"""

# Paths in a box of 24 x 24. From Material Design Icons (Apache 2.0): cloud, white-balance-sunny, moon-waning-crescent,
# water, flash, snowflake, weather-windy. "line" is a rounded bar.
SHAPES = {
    "cloud": "M6.5 20Q4.22 20 2.61 18.43 1 16.85 1 14.58 1 12.63 2.17 11.1 3.35 9.57 5.25 9.15 5.88 6.85 7.75 5.43 9.63 4 "
             "12 4 14.93 4 16.96 6.04 19 8.07 19 11 20.73 11.2 21.86 12.5 23 13.78 23 15.5 23 17.38 21.69 18.69 20.38 20 "
             "18.5 20Z",
    "sun": "M3.55 19.09L4.96 20.5L6.76 18.71L5.34 17.29M12 6C8.69 6 6 8.69 6 12S8.69 18 12 18 18 15.31 18 12C18 "
             "8.68 15.31 6 12 6M20 13H23V11H20M17.24 18.71L19.04 20.5L20.45 19.09L18.66 17.29M20.45 5L19.04 3.6L17"
             ".24 5.39L18.66 6.81M13 1H11V4H13M6.76 5.39L4.96 3.6L3.55 5L5.34 6.81L6.76 5.39M1 13H4V11H1M13 20H11V"
             "23H13",
    "moon": "M2 12A10 10 0 0 0 15 21.54A10 10 0 0 1 15 2.46A10 10 0 0 0 2 12Z",
    "drop": "M12,20A6,6 0 0,1 6,14C6,10 12,3.25 12,3.25C12,3.25 18,10 18,14A6,6 0 0,1 12,20Z",
    "flash": "M7,2V13H10V22L17,10H13L17,2H7Z",
    "flake": "M20.79,13.95L18.46,14.57L16.46,13.44V10.56L18.46,9.43L20.79,10.05L21.31,8.12L19.54,7.65L20,5.88L18.0"
             "7,5.36L17.45,7.69L15.45,8.82L13,7.38V5.12L14.71,3.41L13.29,2L12,3.29L10.71,2L9.29,3.41L11,5.12V7.38L"
             "8.5,8.82L6.5,7.69L5.92,5.36L4,5.88L4.47,7.65L2.7,8.12L3.22,10.05L5.55,9.43L7.55,10.56V13.45L5.55,14."
             "58L3.22,13.96L2.7,15.89L4.47,16.36L4,18.12L5.93,18.64L6.55,16.31L8.55,15.18L11,16.62V18.88L9.29,20.5"
             "9L10.71,22L12,20.71L13.29,22L14.7,20.59L13,18.88V16.62L15.5,15.17L17.5,16.3L18.12,18.63L20,18.12L19."
             "53,16.35L21.3,15.88L20.79,13.95M9.5,10.56L12,9.11L14.5,10.56V13.44L12,14.89L9.5,13.44V10.56Z",
    "ball": "M12,2A10,10 0 0,0 2,12A10,10 0 0,0 12,22A10,10 0 0,0 22,12A10,10 0 0,0 12,2Z",
    "wind": "M4,10A1,1 0 0,1 3,9A1,1 0 0,1 4,8H12A2,2 0 0,0 14,6A2,2 0 0,0 12,4C11.45,4 10.95,4.22 10.59,4.59C10."
             "2,5 9.56,5 9.17,4.59C8.78,4.2 8.78,3.56 9.17,3.17C9.9,2.45 10.9,2 12,2A4,4 0 0,1 16,6A4,4 0 0,1 12,1"
             "0H4M19,12A1,1 0 0,0 20,11A1,1 0 0,0 19,10C18.72,10 18.47,10.11 18.29,10.29C17.9,10.68 17.27,10.68 16"
             ".88,10.29C16.5,9.9 16.5,9.27 16.88,8.88C17.42,8.34 18.17,8 19,8A3,3 0 0,1 22,11A3,3 0 0,1 19,14H5A1,"
             "1 0 0,1 4,13A1,1 0 0,1 5,12H19M18,18H4A1,1 0 0,1 3,17A1,1 0 0,1 4,16H18A3,3 0 0,1 21,19A3,3 0 0,1 18"
             ",22C17.17,22 16.42,21.66 15.88,21.12C15.5,20.73 15.5,20.1 15.88,19.71C16.27,19.32 16.9,19.32 17.29,1"
             "9.71C17.47,19.89 17.72,20 18,20A1,1 0 0,0 19,19A1,1 0 0,0 18,18Z",
    "line": "M3,11H21A1,1 0 0,1 22,12A1,1 0 0,1 21,13H3A1,1 0 0,1 2,12A1,1 0 0,1 3,11Z",
}
# On a dark and on a light background
COLORS = {
    "sun": ("#f7b32b", "#ee9500"),
    "moon": ("#e6d9a8", "#a08a3c"),
    "cloud": ("#b4bfcc", "#8b98a7"),
    "cloud_back": ("#75818f", "#b9c2cc"),
    "rain": ("#4da3ff", "#2b7fd9"),
    "snow": ("#dcebfa", "#6fb0e6"),
}
_HIGH = ("cloud", "cloud", 2.4, -0.6, 0.8)  # a cloud with room for what falls out of it


def _row(color: str, shape: str, size: float, *places: tuple[float, float]) -> list[tuple[str, str, float, float, float]]:
    """The same shape at more places, given by its middle."""
    return [(color, shape, round(x - 12 * size, 2), round(y - 12 * size, 2), size) for x, y in places]


# Glyph of the condition's icon, as in `weather_day` -> parts from the back to the front: colour, shape, x, y, size
ICONS: dict[str, list[tuple[str, str, float, float, float]]] = {
    "\ue58f": [("cloud_back", "cloud", 8.2, 0.2, 0.65), ("cloud", "cloud", 0, 3.2, 0.85)],  # cloudy
    "\ue590": [_HIGH, *_row("cloud_back", "line", 0.8, (11, 18.4), (13.5, 21.6))],  # fog
    "\ue591": [_HIGH, *_row("snow", "ball", 0.17, (7.5, 18.2), (12.5, 18.2), (17.5, 18.2), (10, 22), (15, 22))],  # hail
    "\ue592": [_HIGH, *_row("sun", "flash", 0.55, (12, 17.6))],  # lightning
    "\ue593": [("moon", "moon", 3.5, 0, 1)],  # clear-night
    "\ue594": [("sun", "sun", 7.5, 0.8, 0.68), ("cloud", "cloud", 0, 4.4, 0.8)],  # partlycloudy
    "\ue595": [_HIGH, *_row("rain", "drop", 0.32, (6.5, 18), (12, 18), (17.5, 18), (9.2, 21.3), (14.8, 21.3))],  # pouring
    "\ue596": [_HIGH, *_row("rain", "drop", 0.4, (7, 18.6), (12, 20.6), (17, 18.6))],  # rainy
    "\ue597": [_HIGH, *_row("snow", "flake", 0.3, (6, 18.6), (12, 20.6), (18, 18.6))],  # snowy
    "\ue598": [("sun", "sun", 0, 0, 1)],  # sunny
    "\ue59c": [("cloud", "wind", 0, 0, 1)],  # windy
    "\ue59d": [("cloud_back", "cloud", 6, 0, 0.7), ("cloud", "wind", 0, 5.5, 0.8)],  # windy-variant
    "\ue67d": [_HIGH, *_row("rain", "drop", 0.4, (6.2, 18.8), (18, 18.8)), *_row("sun", "flash", 0.55, (12, 17.6))],  # lightning-rainy
    "\ue67e": [_HIGH, *_row("rain", "drop", 0.4, (7.2, 19)), *_row("snow", "flake", 0.4, (15.2, 19.2))],  # snowy-rainy
}

Layer = tuple[str, str, list[tuple[str, float, float, float]]]  # glyph in the Weather fonts, colour, parts


def layers() -> dict[str, list[Layer]]:
    """Parts of one colour that follow each other are one glyph: fewer drawing commands."""
    result: dict[str, list[Layer]] = {}
    code = 0xE000
    for icon, parts in ICONS.items():
        result[icon] = []
        for color, *part in parts:
            if not result[icon] or result[icon][-1][1] != color:
                result[icon].append((chr(code), color, []))
                code += 1
            result[icon][-1][2].append(tuple(part))
    return result

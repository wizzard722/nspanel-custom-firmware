#!/usr/bin/env python3
"""Generate the Nextion page files and the matching component-ID header.

The layout lives here, in code, so that the HMI (hmi/src/nspanel_custom/pages/*.page.toml)
and the firmware (esphome/nspanel_custom_ids.h) always agree on component IDs.

Run from the repository root:  python3 tools/gen_pages.py
"""

from __future__ import annotations

import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PAGES_DIR = ROOT / "hmi" / "src" / "nspanel_custom" / "pages"
HEADER = ROOT / "esphome" / "nspanel_custom_ids.h"
FIRMWARE = ROOT / "esphome" / "nspanel_custom.yaml"  # read: the version, for the TFT
LAYOUT = ROOT / "layout" / "layout.json"        # written: every page and component, for the HMI editor
OVERRIDES = ROOT / "layout" / "overrides.json"  # read: positions, sizes and fonts changed in the HMI editor

# Colours (dark theme, amber accent)
BG = "#0b1a2e"
FG = "#ffffff"
MUTED = "#9fb3c8"
TILE = "#1c3a5e"
TILE_PRESSED = "#2a5585"
ACCENT = "#f0a020"
NAV = "#13263f"
BOX = BG  # inside of the boxes on the boot screen

# NSPanel EU: 480x320, the right ~30 px sit behind the bezel, so keep x + w <= 450.
SCREEN_W, SCREEN_H, USABLE_W = 480, 320, 450

HOME_SLOTS = 7
HOME_VALUES = 4
ENTITY_ROWS = 8
WEATHER_DAYS = 5
DETAIL_BUTTONS = 6
QR_MAX = 200  # characters of the QR code (a Discovery screen accepts up to 230)
CHIPS = 7
GRID_SLOTS = 8
UTILITY_GROUPS = 8  # utilities page: grid, 6 groups, home (as the integration's utilities settings)
GRAPH_POINTS = 288  # graph page: 24 hours of 5-minute means, one pixel each
GRAPH_H = 200
ALARM_MODES = 4  # mode buttons on the alarm page (e.g. away, home, night, disarm)
DIAG_ROWS = 14   # rows of the diagnostics page (2 columns of 7)

# MDI glyphs: codepoint = U+E000 + the icon's position in the NSPanel Easy icon table
# (nspanel-easy-integration: custom_components/nspanel_easy/data/icon_names.txt).
ICON_HOME = "\ue2db"           # mdi:home
ICON_PREV = "\ue140"           # mdi:chevron-left
ICON_NEXT = "\ue141"           # mdi:chevron-right
ICON_GRID = "\ue56f"           # mdi:view-grid
ICON_PLAY = "\ue409"           # mdi:play
ICON_PAUSE = "\ue3e3"          # mdi:pause
ICON_RESTART = "\ue708"        # mdi:restart
ICON_BACKSPACE = "\ue06d"      # mdi:backspace
ICON_CHECK = "\ue12b"          # mdi:check
ICON_PLUS = "\ue414"           # mdi:plus
ICON_MINUS = "\ue373"          # mdi:minus
ICON_FLOW_IN = "\ue053"        # mdi:arrow-right (utilities: flowing in)
ICON_FLOW_OUT = "\ue04c"       # mdi:arrow-left (utilities: flowing out)


# Icons48 is left out: it holds only weather icons (tools/subset_fonts.py), so the editor must not choose it
FONTS = ("Sarasa16", "Sarasa22", "Sarasa26", "Sarasa72", "Icons32", "JetBrainsMono12")
# What the HMI editor may change; never names, types or the order (IDs). "bg" and "fg" are theme roles (the colours
# follow the theme); "txt" only of an icon (a component in an Icons font), as one MDI glyph.
EDITABLE = ("x", "y", "w", "h", "font", "bg", "fg", "txt")
BG_ROLE_NAMES = {"bg": BG, "tile": TILE, "nav": NAV, "accent": ACCENT}
FG_ROLE_NAMES = {"text": FG, "muted": MUTED}


def is_icon_glyph(value: object) -> bool:
    return isinstance(value, str) and len(value) == 1 and 0xE000 <= ord(value) <= 0xF8FF


def load_overrides() -> dict[str, dict[str, object]]:
    """Changes from the HMI editor, by "page.component" (ADR 0038). Unknown keys are refused."""
    if not OVERRIDES.is_file():
        return {}
    data = json.loads(OVERRIDES.read_text(encoding="utf-8"))
    components = data.get("components", {})
    for key, change in components.items():
        bad = set(change) - set(EDITABLE)
        assert not bad, f"overrides.json: {key} changes {sorted(bad)}; only {EDITABLE} can change"
        if "font" in change:
            assert change["font"] in FONTS, f"overrides.json: {key} has unknown font {change['font']}"
        if "bg" in change:
            assert change["bg"] in BG_ROLE_NAMES, f"overrides.json: {key} has unknown bg role {change['bg']}"
        if "fg" in change:
            assert change["fg"] in FG_ROLE_NAMES, f"overrides.json: {key} has unknown fg role {change['fg']}"
        if "txt" in change:
            assert is_icon_glyph(change["txt"]), f"overrides.json: {key}: txt must be one MDI glyph"
    return components


OVERRIDDEN = load_overrides()
APPLIED: set[str] = set()


def firmware_version() -> str:
    """esphome > project > version, the one place where the version is set."""
    match = re.search(r'^    version: "(\d+\.\d+\.\d+)"', FIRMWARE.read_text(encoding="utf-8"), re.M)
    assert match, f"no project version in {FIRMWARE.name}"
    return match[1]


def toml_value(v: object) -> str:
    if isinstance(v, str):
        return '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
    return str(v)


class Page:
    def __init__(self, name: str) -> None:
        self.name = name
        self.components: list[dict[str, object]] = []

    def add(self, **attrs: object) -> int:
        """Add a component and return its component ID (the page itself is 0)."""
        key = f"{self.name}.{attrs['name']}"
        if key in OVERRIDDEN:
            change = dict(OVERRIDDEN[key])
            if "bg" in change:
                assert str(attrs.get("bco")) in BG_ROLES, f"{key} has a fixed background, no theme role"
                attrs["bco"] = BG_ROLE_NAMES[str(change.pop("bg"))]
            if "fg" in change:
                assert str(attrs.get("pco")) in FG_ROLES, f"{key} has a fixed text colour, no theme role"
                attrs["pco"] = FG_ROLE_NAMES[str(change.pop("fg"))]
                if attrs.get("type") == "button":
                    attrs["pco2"] = attrs["pco"]
            if "txt" in change:
                assert str(attrs.get("font", "")).startswith("Icons"), f"{key}: only the text of an icon can change"
            attrs.update(change)
            APPLIED.add(key)
        x, y, w, h = (attrs.get(k) for k in ("x", "y", "w", "h"))
        if isinstance(x, int) and isinstance(w, int):
            assert x >= 0 and x + w <= USABLE_W, f"{key} reaches past x={USABLE_W}"
        if isinstance(y, int) and isinstance(h, int):
            assert y >= 0 and y + h <= SCREEN_H, f"{key} reaches past y={SCREEN_H}"
        if isinstance(w, int) and isinstance(h, int):
            assert w >= 4 and h >= 4, f"{key} is smaller than 4 x 4"
        self.components.append(attrs)
        return len(self.components)

    def toml(self) -> str:
        lines = [
            "[page]",
            f'name = "{self.name}"',
            'type = "page"',
            "x = 0",
            "y = 0",
            f"w = {SCREEN_W}",
            f"h = {SCREEN_H}",
            "sta = 1",
            f'bco = "{BG}"',
            "",
        ]
        for comp in self.components:
            lines.append("[[component]]")
            lines += [f"{k} = {toml_value(v)}" for k, v in comp.items()]
            lines.append("")
        return "\n".join(lines)


BOOT_STEPS = 6
BOOT_LOG_LINES = 14
# Monospaced font for the boot log, made in CI from JetBrains Mono (OFL) by `nxwright font`.
MONO = "JetBrainsMono12"
# The device facts on the boot screen, top to bottom (the firmware fills boot_cards in this order).
BOOT_CARDS = ("Firmware", "Start", "ESPHome", "IP", "Wi-Fi", "MAC", "Free heap", "PSRAM", "Uptime")


def text(name: str, x: int, y: int, w: int, h: int, font: str, color: str = FG, xcen: int = 0,
         txt: str = "", maxl: int = 30, touch: bool = False, bco: str = BG, wrap: bool = False) -> dict[str, object]:
    comp: dict[str, object] = {"name": name, "type": "text"}
    if touch:
        comp["sendkey"] = 3
    comp.update(x=x, y=y, w=w, h=h, sta=1, font=font, bco=bco, pco=color, xcen=xcen, txt=txt, txt_maxl=maxl)
    if wrap:
        comp["isbr"] = 1
        comp["ycen"] = 0
    return comp


def button(name: str, x: int, y: int, w: int, h: int, font: str, txt: str = "", maxl: int = 8,
           bco: str = TILE, bco2: str = TILE_PRESSED, color: str = FG) -> dict[str, object]:
    return {
        "name": name, "type": "button", "sendkey": 3, "x": x, "y": y, "w": w, "h": h, "sta": 1, "style": 0,
        "font": font, "bco": bco, "bco2": bco2, "pco": color, "pco2": color, "txt": txt, "txt_maxl": maxl,
    }


def slot(page: Page, prefix: str, n: int, x: int, y: int, w: int, icon_h: int = 70,
         label_h: int = 38) -> tuple[int, int]:
    """A slot is an icon button with a label under it; both report touches."""
    icon_id = page.add(**button(f"{prefix}{n}i", x, y, w, icon_h, "Icons32", ""))
    label_id = page.add(**text(f"{prefix}{n}l", x, y + icon_h, w, label_h, "Sarasa16", MUTED, 1, "", 40,
                               touch=True, bco=TILE))
    return icon_id, label_id


BG_ROLES = {BG: "THEME_BG", TILE: "THEME_TILE", NAV: "THEME_NAV", ACCENT: "THEME_ACCENT"}
FG_ROLES = {FG: "THEME_TEXT", MUTED: "THEME_MUTED"}


def rgb565(color: str) -> int:
    r, g, b = int(color[1:3], 16), int(color[3:5], 16), int(color[5:7], 16)
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def cpp_string(value: str) -> str:
    return '"' + "".join(c if c.isascii() and c not in '"\\' else "\\u{:04x}".format(ord(c)) if not c.isascii()
                         else "\\" + c for c in value) + '"'


def theme_table(pages: list[Page]) -> list[str]:
    """C++ table: which theme colour each component's background and text take."""
    rows = []
    for page_id, page in enumerate(pages):
        for comp in page.components:
            bco, pco = comp.get("bco"), comp.get("pco")
            if bco is None or str(bco) not in BG_ROLES:
                continue  # timers, variables, and fixed colours such as the QR code (black on white)
            fg = FG_ROLES.get(str(pco), "THEME_NONE")
            if comp.get("type") == "waveform":
                fg, pco = "THEME_NONE", FG  # its lines (pco0, gdc) are set by the firmware
            if str(comp["name"]).endswith("i") and str(comp["name"])[:2] in ("hs", "gs"):
                fg = "THEME_NONE"  # slot icons take the slot's own colour
            pressed = 1 if comp.get("type") == "button" else 0
            bco2, pco2 = comp.get("bco2", bco), comp.get("pco2", pco)
            rows.append(f'    {{{page_id}, "{comp["name"]}", {BG_ROLES[str(bco)]}, {fg}, {pressed}, '
                        f'{rgb565(str(bco))}, {rgb565(str(pco))}, {rgb565(str(bco2))}, {rgb565(str(pco2))}, '
                        f'{cpp_string(str(comp.get("txt", "")))}}},')
    return [
        "enum ThemeRole : uint8_t { THEME_BG, THEME_TILE, THEME_NAV, THEME_TEXT, THEME_MUTED, THEME_ACCENT, "
        "THEME_TILE_PRESSED, THEME_NONE };",
        "",
        "struct ThemedComponent {",
        "  uint8_t page;",
        "  const char *name;",
        "  ThemeRole bg;",
        "  ThemeRole fg;",
        "  uint8_t pressed;  // 1: button, also set its pressed colours",
        "  // What the compiled display shows after a page load, so the firmware sends only differences.",
        "  uint16_t default_bco, default_pco, default_bco2, default_pco2;",
        "  const char *default_txt;",
        "};",
        "",
        "// The colours compiled into the display, in ThemeRole order (accent: amber).",
        "static const uint16_t DEFAULT_THEME[7] = {"
        + ", ".join(str(rgb565(c)) for c in (BG, TILE, NAV, FG, MUTED, ACCENT, TILE_PRESSED)) + "};",
        "",
        "static const ThemedComponent THEMED_COMPONENTS[] = {",
        *rows,
        "};",
        "",
        "static const char *const PAGE_NAMES[] = {" + ", ".join(f'"{pg.name}"' for pg in pages) + "};",
        "",
    ]


def build() -> tuple[list[Page], list[str]]:
    defs: list[str] = []

    # ---- page 0: home ----
    # Phase 3 (approved): a top bar with the room and 7 chips, clock and weather, 4 values, 7 buttons and the grid
    # button, and the bars of the two hardware buttons along the bottom edge.
    home = Page("home")
    home.add(**text("t_room", 12, 2, 170, 28, "Sarasa16", MUTED, maxl=30))
    for n in range(1, CHIPS + 1):
        home.add(**text(f"c{n}", 186 + (n - 1) * 36, 0, 34, 32, "Icons32", MUTED, 1, "", 4))
    h_clock = home.add(**text("t_time", 10, 30, 230, 80, "Sarasa72", txt="00:00", maxl=8, touch=True))
    home.add(**text("t_date", 14, 108, 230, 22, "Sarasa16", MUTED, maxl=40))
    h_weather = home.add(**text("i_weather", 250, 34, 60, 60, "Icons48", FG, 1, "", 8, touch=True))
    home.add(**text("t_temp_out", 312, 38, 126, 32, "Sarasa26", FG, 2, "", 12))
    home.add(**text("t_temp_in", 312, 72, 126, 28, "Sarasa22", MUTED, 2, "", 12))
    home.add(**text("t_status", 250, 104, 188, 22, "Sarasa16", MUTED, 2, "", 60))
    value_ids = []
    for n in range(1, HOME_VALUES + 1):
        x = 12 + (n - 1) * 108
        vi = home.add(**text(f"v{n}i", x, 132, 34, 40, "Icons32", FG, 1, "", 4, touch=True, bco=TILE))
        vt = home.add(**text(f"v{n}t", x + 34, 132, 68, 40, "Sarasa22", FG, 0, "", 12, touch=True, bco=TILE))
        value_ids.append((vi, vt))
    home_ids = [slot(home, "hs", n, 12 + (n - 1) * 54, 180, 50, 70, 26) for n in range(1, HOME_SLOTS + 1)]
    more = home.add(**button("b_more", 12 + HOME_SLOTS * 54, 180, 50, 96, "Icons32", ICON_GRID, bco=NAV))
    home.add(**text("t_hwl", 12, 304, 210, 6, "Sarasa16", FG, maxl=1, bco=NAV))
    home.add(**text("t_hwr", 228, 304, 210, 6, "Sarasa16", FG, maxl=1, bco=NAV))

    # ---- page 1: grid (one page, filled per grid page by the firmware) ----
    grid = Page("grid")
    grid.add(**text("t_title", 15, 4, 330, 36, "Sarasa26", maxl=40))
    grid.add(**text("t_index", 350, 8, 95, 30, "Sarasa16", MUTED, 2, "", 8))
    grid_ids = [slot(grid, "gs", n, 15 + ((n - 1) % 4) * 108, 44 + ((n - 1) // 4) * 114, 100)
                for n in range(1, GRID_SLOTS + 1)]
    g_home = grid.add(**button("b_home", 15, 274, 136, 44, "Icons32", ICON_HOME, bco=NAV))
    g_prev = grid.add(**button("b_prev", 157, 274, 136, 44, "Icons32", ICON_PREV, bco=NAV))
    g_next = grid.add(**button("b_next", 299, 274, 136, 44, "Icons32", ICON_NEXT, bco=NAV))

    # ---- page 2: notification ----
    notify = Page("notify")
    notify.add(**text("t_ntitle", 15, 10, 420, 36, "Sarasa26", maxl=48))
    notify.add(**text("t_ntext", 15, 52, 420, 200, "Sarasa22", MUTED, maxl=255, wrap=True))
    n_action = notify.add(**button("b_naction", 15, 262, 212, 50, "Sarasa22", "", 20))
    n_ok = notify.add(**button("b_ok", 233, 262, 202, 50, "Sarasa22", "OK", 12, bco=NAV))

    # ---- page 3: boot (the display starts here; program.nx opens it by name) ----
    # Mockup 11 "Classic" at 480x320: header with step and percentage, a bar of 6 steps, then two boxes with an
    # accent border: 9 device facts on the left, the last 14 log lines in ESPHome style on the right.
    boot = Page("boot")
    boot.add(**text("t_btitle", 12, 2, 300, 28, "Sarasa22", txt="Starting up", maxl=24))
    boot.add(**text("t_bpct", 330, 2, 108, 28, "Sarasa22", ACCENT, 2, "0%", 5))
    boot.add(**text("t_bsub", 12, 30, 426, 18, "Sarasa16", MUTED, txt="NSPanel", maxl=60))
    for n in range(1, BOOT_STEPS + 1):
        boot.add(**text(f"t_bstep{n}", 12 + (n - 1) * 72, 52, 69, 5, "Sarasa16", FG, maxl=1, bco=NAV))
    box_y, box_h = 62, 252
    for name, x, w in (("t_bfacts", 12, 140), ("t_blogbox", 158, 280)):
        boot.add(**text(f"{name}_b", x, box_y, w, box_h, MONO, FG, maxl=1, bco=ACCENT))  # the border
        boot.add(**text(name, x + 1, box_y + 1, w - 2, box_h - 2, MONO, FG, maxl=1, bco=BOX))
    for n in range(1, len(BOOT_CARDS) + 1):
        y = box_y + 6 + (n - 1) * 27
        boot.add(**text(f"t_bk{n}", 20, y, 56, 24, MONO, MUTED, txt=BOOT_CARDS[n - 1], maxl=12, bco=BOX))
        boot.add(**text(f"t_bv{n}", 76, y, 68, 24, MONO, FG, 2, "-", 16, bco=BOX))
    for n in range(1, BOOT_LOG_LINES + 1):
        boot.add(**text(f"t_bl{n}", 165, box_y + 6 + (n - 1) * 17, 268, 17, MONO, MUTED, maxl=64, bco=BOX))
    # A global text variable (sta 1 = text); the firmware reads it at start. Last, so that no component ID moves.
    boot.add(name="v_tft", type="variable", vscope=1, sta=1, txt=firmware_version(), txt_maxl=16)

    # ---- page 4: entities (one page, filled per entity page 1-4): 8 entities in 2 columns ----
    ents = Page("entities")
    ents.add(**text("t_etitle", 15, 4, 330, 36, "Sarasa26", maxl=40))
    ents.add(**text("t_eindex", 350, 8, 88, 30, "Sarasa16", MUTED, 2, "", 8))
    ent_ids = []
    for n in range(1, ENTITY_ROWS + 1):
        x, y = 12 + (n - 1) % 2 * 216, 44 + (n - 1) // 2 * 56
        icon = ents.add(**text(f"e{n}i", x, y, 36, 52, "Icons32", FG, 1, "", 4, touch=True, bco=TILE))
        ents.add(**text(f"e{n}n", x + 36, y, 174, 22, "Sarasa16", MUTED, 0, "", 40, bco=TILE))
        value = ents.add(**text(f"e{n}v", x + 36, y + 22, 174, 30, "Sarasa22", FG, 0, "", 30, touch=True, bco=TILE))
        ent_ids.append((icon, value))
    e_home = ents.add(**button("b_ehome", 15, 274, 136, 44, "Icons32", ICON_HOME, bco=NAV))
    e_prev = ents.add(**button("b_eprev", 157, 274, 136, 44, "Icons32", ICON_PREV, bco=NAV))
    e_next = ents.add(**button("b_enext", 299, 274, 136, 44, "Icons32", ICON_NEXT, bco=NAV))

    # ---- page 5: weather: 5 days ----
    weather = Page("weather")
    weather.add(**text("t_wtitle", 15, 4, 330, 36, "Sarasa26", txt="Weather", maxl=40))
    for n in range(1, WEATHER_DAYS + 1):
        x = 12 + (n - 1) * 86
        weather.add(**text(f"w{n}d", x, 48, 82, 26, "Sarasa16", MUTED, 1, "", 12, bco=TILE))
        weather.add(**text(f"w{n}i", x, 74, 82, 64, "Icons48", FG, 1, "", 4, bco=TILE))
        weather.add(**text(f"w{n}h", x, 138, 82, 32, "Sarasa22", FG, 1, "", 10, bco=TILE))
        weather.add(**text(f"w{n}l", x, 170, 82, 26, "Sarasa16", MUTED, 1, "", 10, bco=TILE))
        weather.add(**text(f"w{n}p", x, 196, 82, 26, "Sarasa16", MUTED, 1, "", 10, bco=TILE))
    w_home = weather.add(**button("b_whome", 15, 274, 420, 44, "Icons32", ICON_HOME, bco=NAV))

    # ---- page 6: clock (screensaver): time, date and outdoor temperature; any touch goes home ----
    clock = Page("clock")
    k_touch = clock.add(**text("t_kbg", 0, 0, 450, 320, "Sarasa16", MUTED, maxl=1, touch=True))
    clock.add(**text("t_ktime", 0, 70, 450, 90, "Sarasa72", FG, 1, "00:00", 8, touch=True))
    clock.add(**text("t_kdate", 0, 165, 450, 30, "Sarasa22", MUTED, 1, "", 40, touch=True))
    clock.add(**text("t_ktemp", 0, 200, 450, 32, "Sarasa26", MUTED, 1, "", 12, touch=True))

    # ---- page 7: details of one entity: icon, state, info and up to 6 control buttons the integration defines ----
    det = Page("details")
    det.add(**text("t_dtitle", 15, 4, 423, 36, "Sarasa26", maxl=40))
    det.add(**text("i_dicon", 12, 44, 64, 64, "Icons32", FG, 1, "", 4))
    det.add(**text("t_dstate", 84, 46, 354, 36, "Sarasa26", FG, 0, "", 30))
    det.add(**text("t_dinfo", 84, 84, 354, 48, "Sarasa16", MUTED, 0, "", 120, wrap=True))
    det_ids = []
    for n in range(1, DETAIL_BUTTONS + 1):
        x = 12 + (n - 1) * 72
        icon = det.add(**button(f"d{n}i", x, 140, 66, 64, "Icons32", ""))
        label = det.add(**text(f"d{n}l", x, 204, 66, 26, "Sarasa16", MUTED, 1, "", 12, touch=True, bco=TILE))
        det_ids.append((icon, label))
    d_back = det.add(**button("b_dback", 15, 274, 420, 44, "Icons32", ICON_PREV, bco=NAV))

    # ---- page 8: QR code (e.g. guest Wi-Fi): title, the code and a line of text; in the page ring ----
    qr = Page("qrcode")
    qr.add(**text("t_qtitle", 15, 4, 423, 36, "Sarasa26", maxl=40))
    qr.add(name="q_code", type="qr-code", x=127, y=44, w=196, h=196, sta=1, bco="#ffffff", pco="#000000", txt="",
           txt_maxl=QR_MAX)
    qr.add(**text("t_qtext", 15, 244, 423, 26, "Sarasa16", MUTED, 1, "", 60))
    q_home = qr.add(**button("b_qhome", 15, 274, 136, 44, "Icons32", ICON_HOME, bco=NAV))
    q_prev = qr.add(**button("b_qprev", 157, 274, 136, 44, "Icons32", ICON_PREV, bco=NAV))
    q_next = qr.add(**button("b_qnext", 299, 274, 136, 44, "Icons32", ICON_NEXT, bco=NAV))

    # ---- page 9: utilities (energy dashboard): 8 groups with icon, label, two values and a flow arrow ----
    util = Page("utilities")
    util.add(**text("t_utitle", 15, 4, 423, 36, "Sarasa26", maxl=40))
    for n in range(1, UTILITY_GROUPS + 1):
        x, y = 12 + (n - 1) % 4 * 108, 44 + (n - 1) // 4 * 114
        util.add(**text(f"u{n}i", x, y, 52, 40, "Icons32", FG, 1, "", 4, bco=TILE))
        util.add(**text(f"u{n}f", x + 52, y, 50, 40, "Icons32", MUTED, 1, "", 4, bco=TILE))
        util.add(**text(f"u{n}l", x, y + 40, 102, 22, "Sarasa16", MUTED, 1, "", 20, bco=TILE))
        util.add(**text(f"u{n}a", x, y + 62, 102, 26, "Sarasa22", FG, 1, "", 16, bco=TILE))
        util.add(**text(f"u{n}b", x, y + 88, 102, 22, "Sarasa16", MUTED, 1, "", 16, bco=TILE))
    u_home = util.add(**button("b_uhome", 15, 274, 136, 44, "Icons32", ICON_HOME, bco=NAV))
    u_prev = util.add(**button("b_uprev", 157, 274, 136, 44, "Icons32", ICON_PREV, bco=NAV))
    u_next = util.add(**button("b_unext", 299, 274, 136, 44, "Icons32", ICON_NEXT, bco=NAV))

    # ---- page 10: graph of a home value: the last 24 hours, with the value now, highest, lowest and mean ----
    graph = Page("graph")
    graph.add(**text("i_gicon", 12, 4, 40, 36, "Icons32", FG, 1, "", 4))
    graph.add(**text("t_gtitle", 54, 4, 384, 36, "Sarasa26", maxl=40))
    wave = graph.add(name="g_wave", type="waveform", x=12, y=46, w=GRAPH_POINTS, h=GRAPH_H, sta=1, bco=TILE,
                     gdc=rgb565(NAV), gdw=48, gdh=50, ch=1, dir=0, pco0=rgb565(ACCENT))
    graph.add(**text("t_gfrom", 12, 248, 100, 22, "Sarasa16", MUTED, 0, "-24 h", 12))
    graph.add(**text("t_gto", 200, 248, 100, 22, "Sarasa16", MUTED, 2, "now", 12))
    graph.add(**text("t_gnow", 310, 46, 128, 40, "Sarasa26", FG, 2, "", 20, bco=TILE))
    for n, (name, label) in enumerate((("t_gmax", "Highest"), ("t_gmin", "Lowest"), ("t_gavg", "Mean"))):
        y = 92 + n * 52
        graph.add(**text(f"{name}l", 310, y, 128, 22, "Sarasa16", MUTED, 2, label, 12, bco=TILE))
        graph.add(**text(name, 310, y + 22, 128, 26, "Sarasa22", FG, 2, "", 20, bco=TILE))
    gr_back = graph.add(**button("b_gback", 15, 274, 420, 44, "Icons32", ICON_PREV, bco=NAV))

    touch: list[tuple[str, int]] = []  # (constant name, component ID) of the touch areas of pages 11-15

    # ---- page 11: kitchen timer: runs on the panel, the buzzer sounds at zero ----
    tmr = Page("timer")
    tmr.add(**text("t_ttitle", 15, 4, 423, 36, "Sarasa26", txt="Timer", maxl=40))
    tmr.add(**text("t_tleft", 15, 44, 423, 90, "Sarasa72", FG, 1, "00:00", 10))
    tmr.add(**text("t_tstate", 15, 136, 423, 30, "Sarasa22", MUTED, 1, "", 40))
    for n, (name, label) in enumerate((("TIMER_MINUS1", "-1 min"), ("TIMER_PLUS1", "+1 min"),
                                       ("TIMER_PLUS5", "+5 min"), ("TIMER_PLUS10", "+10 min"))):
        touch.append((name, tmr.add(**button(f"b_t{n + 1}", 15 + n * 106, 170, 100, 50, "Sarasa22", label, 8))))
    touch.append(("TIMER_START", tmr.add(**button("b_tstart", 15, 224, 207, 46, "Icons32", ICON_PLAY))))
    touch.append(("TIMER_RESET", tmr.add(**button("b_treset", 228, 224, 207, 46, "Icons32", ICON_RESTART))))
    touch.append(("TIMER_HOME", tmr.add(**button("b_thome", 15, 274, 136, 44, "Icons32", ICON_HOME, bco=NAV))))
    touch.append(("TIMER_PREV", tmr.add(**button("b_tprev", 157, 274, 136, 44, "Icons32", ICON_PREV, bco=NAV))))
    touch.append(("TIMER_NEXT", tmr.add(**button("b_tnext", 299, 274, 136, 44, "Icons32", ICON_NEXT, bco=NAV))))

    # ---- page 12: alarm: a keypad for the code (checked by Home Assistant, never on the panel), state, modes ----
    alarm = Page("alarm")
    alarm.add(**text("t_atitle", 15, 4, 423, 30, "Sarasa22", maxl=40))
    alarm.add(**text("t_apin", 15, 38, 222, 42, "Sarasa26", FG, 1, "", 12, bco=TILE))
    alarm.add(**text("t_astate", 244, 38, 194, 42, "Sarasa22", FG, 1, "", 30, bco=TILE))
    keys = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "del", "0", "ok"]
    for n, key in enumerate(keys):
        x, y = 15 + n % 3 * 76, 84 + n // 3 * 52
        label = {"del": ICON_BACKSPACE, "ok": ICON_CHECK}.get(key, key)
        font = "Icons32" if key in ("del", "ok") else "Sarasa26"
        cid = alarm.add(**button(f"b_k{key}", x, y, 72, 48, font, label, 4))
        touch.append((f"ALARM_KEY_{key.upper()}", cid))
    for n in range(1, ALARM_MODES + 1):
        touch.append((f"ALARM_MODE{n}", alarm.add(**button(f"b_am{n}", 244, 84 + (n - 1) * 48, 194, 44,
                                                          "Sarasa22", "", 20))))
    touch.append(("ALARM_HOME", alarm.add(**button("b_ahome", 244, 276, 194, 40, "Icons32", ICON_HOME, bco=NAV))))

    # ---- page 13: countdown (alarm arming, exit delay): runs on the panel; "Use panel" hides it ----
    cd = Page("countdown")
    cd.add(**text("t_ctitle", 15, 10, 423, 36, "Sarasa26", FG, 1, "", 40))
    cd.add(**text("t_cnum", 15, 56, 423, 110, "Sarasa72", ACCENT, 1, "", 6))
    cd.add(**text("t_csub", 15, 170, 423, 30, "Sarasa22", MUTED, 1, "", 60))
    touch.append(("COUNTDOWN_USE", cd.add(**button("b_cuse", 15, 220, 207, 90, "Sarasa22", "Use panel", 16))))
    touch.append(("COUNTDOWN_ALARM", cd.add(**button("b_calarm", 228, 220, 207, 90, "Sarasa22", "Disarm", 16))))

    # ---- page 14: thermostat on the panel (ESPHome climate on a relay with the panel's own sensor) ----
    th = Page("thermostat")
    th.add(**text("t_htitle", 15, 4, 423, 36, "Sarasa26", txt="Thermostat", maxl=40))
    th.add(**text("t_hcur", 15, 50, 200, 80, "Sarasa72", FG, 1, "", 10, bco=TILE))
    th.add(**text("t_hcurl", 15, 130, 200, 26, "Sarasa16", MUTED, 1, "Room", 16, bco=TILE))
    th.add(**text("t_hset", 285, 50, 100, 106, "Sarasa26", ACCENT, 1, "", 10, bco=TILE))
    touch.append(("THERMO_DOWN", th.add(**button("b_hdown", 225, 50, 56, 106, "Icons32", ICON_MINUS))))
    touch.append(("THERMO_UP", th.add(**button("b_hup", 389, 50, 49, 106, "Icons32", ICON_PLUS))))
    th.add(**text("t_hstate", 15, 164, 423, 30, "Sarasa22", MUTED, 1, "", 40))
    for n, (name, label) in enumerate((("THERMO_HEAT", "Heat"), ("THERMO_OFF", "Off"))):
        touch.append((name, th.add(**button(f"b_hm{n + 1}", 15 + n * 214, 200, 209, 66, "Sarasa22", label, 16))))
    touch.append(("THERMO_HOME", th.add(**button("b_hhome", 15, 274, 136, 44, "Icons32", ICON_HOME, bco=NAV))))
    touch.append(("THERMO_PREV", th.add(**button("b_hprev", 157, 274, 136, 44, "Icons32", ICON_PREV, bco=NAV))))
    touch.append(("THERMO_NEXT", th.add(**button("b_hnext", 299, 274, 136, 44, "Icons32", ICON_NEXT, bco=NAV))))

    # ---- page 15: diagnostics: 14 facts in 2 columns; opened by holding the clock on home ----
    diag = Page("diag")
    diag.add(**text("t_xtitle", 15, 4, 423, 36, "Sarasa26", txt="Diagnostics", maxl=40))
    for n in range(1, DIAG_ROWS + 1):
        x, y = 12 + (n - 1) // 7 * 216, 44 + (n - 1) % 7 * 32
        diag.add(**text(f"t_xk{n}", x, y, 84, 30, MONO, MUTED, 0, "", 16, bco=TILE))
        diag.add(**text(f"t_xv{n}", x + 84, y, 126, 30, MONO, FG, 2, "", 24, bco=TILE))
    touch.append(("DIAG_HOME", diag.add(**button("b_xhome", 15, 274, 420, 44, "Icons32", ICON_HOME, bco=NAV))))

    pages = [home, grid, notify, boot, ents, weather, clock, det, qr, util, graph, tmr, alarm, cd, th, diag]
    defs += [
        "#pragma once",
        "// Generated by tools/gen_pages.py - do not edit by hand.",
        "#include <cstdint>",
        "",
        "namespace nspanel_custom {",
        "",
        "static const uint8_t PAGE_HOME = 0;",
        "static const uint8_t PAGE_GRID = 1;",
        "static const uint8_t PAGE_NOTIFY = 2;",
        "static const uint8_t PAGE_BOOT = 3;",
        "static const uint8_t PAGE_ENTITIES = 4;",
        "static const uint8_t PAGE_WEATHER = 5;",
        "static const uint8_t PAGE_CLOCK = 6;",
        "static const uint8_t PAGE_DETAILS = 7;",
        "static const uint8_t PAGE_QRCODE = 8;",
        "static const uint8_t PAGE_UTILITIES = 9;",
        "static const uint8_t PAGE_GRAPH = 10;",
        "static const uint8_t PAGE_TIMER = 11;",
        "static const uint8_t PAGE_ALARM = 12;",
        "static const uint8_t PAGE_COUNTDOWN = 13;",
        "static const uint8_t PAGE_THERMOSTAT = 14;",
        "static const uint8_t PAGE_DIAG = 15;",
        f"static const uint8_t ALARM_MODES = {ALARM_MODES};",
        f"static const uint8_t DIAG_ROWS = {DIAG_ROWS};",
        f"static const char *const ICON_PLAY = {cpp_string(ICON_PLAY)};",
        f"static const char *const ICON_PAUSE = {cpp_string(ICON_PAUSE)};",
        f"static const uint8_t UTILITY_GROUPS = {UTILITY_GROUPS};",
        f"static const uint16_t GRAPH_POINTS = {GRAPH_POINTS};",
        f"static const uint8_t GRAPH_H = {GRAPH_H};",
        f"static const char *const ICON_FLOW_IN = {cpp_string(ICON_FLOW_IN)};",
        f"static const char *const ICON_FLOW_OUT = {cpp_string(ICON_FLOW_OUT)};",
        f"static const uint8_t QR_MAX = {QR_MAX};",
        f"static const uint8_t DETAIL_BUTTONS = {DETAIL_BUTTONS};",
        f"static const uint8_t ENTITY_ROWS = {ENTITY_ROWS};",
        f"static const uint8_t WEATHER_DAYS = {WEATHER_DAYS};",
        f"static const uint8_t BOOT_STEPS = {BOOT_STEPS};",
        f"static const uint8_t BOOT_LOG_LINES = {BOOT_LOG_LINES};",
        f"static const uint8_t BOOT_CARDS = {len(BOOT_CARDS)};",
        f"static const uint8_t HOME_SLOTS = {HOME_SLOTS};",
        f"static const uint8_t GRID_SLOTS = {GRID_SLOTS};",
        f"static const uint8_t HOME_VALUES = {HOME_VALUES};",
        f"static const uint8_t CHIPS = {CHIPS};",
        "",
        "// Component IDs that report touches.",
        f"static const uint8_t HOME_MORE = {more};",
        f"static const uint8_t GRID_HOME = {g_home};",
        f"static const uint8_t GRID_PREV = {g_prev};",
        f"static const uint8_t GRID_NEXT = {g_next};",
        f"static const uint8_t NOTIFY_OK = {n_ok};",
        f"static const uint8_t NOTIFY_ACTION = {n_action};",
        f"static const uint8_t HOME_WEATHER = {h_weather};",
        f"static const uint8_t ENT_HOME = {e_home};",
        f"static const uint8_t ENT_PREV = {e_prev};",
        f"static const uint8_t ENT_NEXT = {e_next};",
        f"static const uint8_t WEATHER_HOME = {w_home};",
        f"static const uint8_t CLOCK_TOUCH = {k_touch};",
        f"static const uint8_t DETAILS_BACK = {d_back};",
        f"static const uint8_t QR_HOME = {q_home};",
        f"static const uint8_t QR_PREV = {q_prev};",
        f"static const uint8_t QR_NEXT = {q_next};",
        f"static const uint8_t UTIL_HOME = {u_home};",
        f"static const uint8_t UTIL_PREV = {u_prev};",
        f"static const uint8_t UTIL_NEXT = {u_next};",
        f"static const uint8_t GRAPH_WAVE = {wave};",
        f"static const uint8_t GRAPH_BACK = {gr_back};",
        f"static const uint8_t HOME_CLOCK = {h_clock};",
        *[f"static const uint8_t {name} = {cid};" for name, cid in touch],
        "",
        "// Slot number (1-based) for a touched component ID, 0 if it is not a slot.",
        "inline uint8_t home_slot_for(uint8_t component_id) {",
    ]
    for n, (a, b) in enumerate(home_ids, 1):
        defs.append(f"  if (component_id == {a} || component_id == {b}) return {n};")
    defs += ["  return 0;", "}", "", "inline uint8_t grid_slot_for(uint8_t component_id) {"]
    for n, (a, b) in enumerate(grid_ids, 1):
        defs.append(f"  if (component_id == {a} || component_id == {b}) return {n};")
    defs += ["  return 0;", "}", "", "inline uint8_t entity_row_for(uint8_t component_id) {"]
    for n, (a, b) in enumerate(ent_ids, 1):
        defs.append(f"  if (component_id == {a} || component_id == {b}) return {n};")
    defs += ["  return 0;", "}", "", "inline uint8_t home_value_for(uint8_t component_id) {"]
    for n, (a, b) in enumerate(value_ids, 1):
        defs.append(f"  if (component_id == {a} || component_id == {b}) return {n};")
    defs += ["  return 0;", "}", "", "inline uint8_t detail_button_for(uint8_t component_id) {"]
    for n, (a, b) in enumerate(det_ids, 1):
        defs.append(f"  if (component_id == {a} || component_id == {b}) return {n};")
    defs += ["  return 0;", "}", ""]
    defs += theme_table(pages)
    defs += ["}  // namespace nspanel_custom", ""]

    return pages, defs


def _box(comp: dict[str, object]) -> tuple[int, int, int, int]:
    return int(comp["x"]), int(comp["y"]), int(comp["w"]), int(comp["h"])  # type: ignore[call-overload]


def check_overrides(pages: list[Page]) -> None:
    """Every override names a component, and a moved touch area does not overlap another touch area."""
    unknown = set(OVERRIDDEN) - APPLIED
    assert not unknown, f"overrides.json names components that do not exist: {sorted(unknown)}"
    for page in pages:
        touch = [c for c in page.components if c.get("sendkey") == 3 and "x" in c]
        for comp in touch:
            if f"{page.name}.{comp['name']}" not in OVERRIDDEN:
                continue
            x, y, w, h = _box(comp)
            for other in touch:
                if other is comp:
                    continue
                ox, oy, ow, oh = _box(other)
                assert x + w <= ox or ox + ow <= x or y + h <= oy or oy + oh <= y, (
                    f"{page.name}.{comp['name']} overlaps the touch area {other['name']}"
                )


ROLE_NAMES_BG = {colour: name for name, colour in BG_ROLE_NAMES.items()}
ROLE_NAMES_FG = {colour: name for name, colour in FG_ROLE_NAMES.items()}


def layout_json(pages: list[Page]) -> str:
    """The layout for the HMI editor: pages and components with what it may change and what it must keep."""
    return json.dumps(
        {
            "version": 1,
            "screen": {"w": SCREEN_W, "h": SCREEN_H, "usable_w": USABLE_W},
            "fonts": list(FONTS),
            "editable": list(EDITABLE),
            "pages": [
                {
                    "name": page.name,
                    "components": [
                        {
                            "name": c["name"],
                            "type": c["type"],
                            "x": c.get("x"),
                            "y": c.get("y"),
                            "w": c.get("w"),
                            "h": c.get("h"),
                            "font": c.get("font"),
                            "touch": c.get("sendkey") == 3,
                            "bco": c.get("bco"),
                            "bg": ROLE_NAMES_BG.get(str(c.get("bco"))),
                            "fg": ROLE_NAMES_FG.get(str(c.get("pco"))),
                            "txt": c.get("txt", ""),
                        }
                        for c in page.components
                        if "x" in c
                    ],
                }
                for page in pages
            ],
        },
        indent=1,
        ensure_ascii=False,
    ) + "\n"


def main() -> None:
    pages, header = build()
    check_overrides(pages)
    PAGES_DIR.mkdir(parents=True, exist_ok=True)
    for page in pages:
        (PAGES_DIR / f"{page.name}.page.toml").write_text(page.toml(), encoding="utf-8")
    HEADER.write_text("\n".join(header), encoding="utf-8")
    LAYOUT.parent.mkdir(parents=True, exist_ok=True)
    LAYOUT.write_text(layout_json(pages), encoding="utf-8")
    print(f"Wrote {len(pages)} pages and {HEADER.relative_to(ROOT)}")


if __name__ == "__main__":
    main()

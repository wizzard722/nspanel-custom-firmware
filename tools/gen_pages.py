#!/usr/bin/env python3
"""Generate the Nextion page files and the matching component-ID header.

The layout lives here, in code, so that the HMI (hmi/src/nspanel_custom/pages/*.page.toml)
and the firmware (esphome/nspanel_custom_ids.h) always agree on component IDs.

Run from the repository root:  python3 tools/gen_pages.py
"""

from __future__ import annotations

import json
import re
import struct
import tomllib

import weather_icons
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP = ROOT / "hmi" / "src" / "nspanel_custom" / "app.toml"  # read: the pictures and fonts, in the order of their IDs
PAGES_DIR = ROOT / "hmi" / "src" / "nspanel_custom" / "pages"
HEADER = ROOT / "esphome" / "nspanel_custom_ids.h"
FIRMWARE = ROOT / "esphome" / "nspanel_custom.yaml"  # read: the version, for the TFT
LAYOUT = ROOT / "layout" / "layout.json"        # written: every page and component, for the HMI editor
OVERRIDES = ROOT / "layout" / "overrides.json"  # read: positions, sizes and fonts changed in the HMI editor

# Colours: the dark theme of the mockups, the integration's default theme "graphite" (ADR 0041)
BG = "#080c10"
FG = "#e8ecf2"
MUTED = "#8e98a8"
TILE = "#181c28"
TILE_PRESSED = "#2e2615"  # also a tile that is on
ACCENT = "#f5a524"
NAV = "#232a35"  # also the border of a tile that is off
BOX = BG  # inside of the boxes on the boot screen

# Background pictures (ADR 0048): a theme with one of these names shows it, on home and the button pages.
RESOURCES = tomllib.loads(APP.read_text(encoding="utf-8"))
BACKGROUNDS = RESOURCES["pictures"]
BACKGROUND_COLORS = {  # text and muted of the integration's theme with the same name
    "canal-houses": ("#f2f4fb", "#a3aed0"),
    "polder": ("#fff4e8", "#d3c1cc"),
    "horizon": ("#f7f1ea", "#a89ea6"),
    "dunes": ("#2a2a24", "#5f6157"),
    "contours": ("#e9eff1", "#93a5ac"),
}

# NSPanel EU: 480x320, the right ~30 px sit behind the bezel, so keep x + w <= 450.
SCREEN_W, SCREEN_H, USABLE_W = 480, 320, 450

HOME_SLOTS = 7
HOME_VALUES = 5
HOME_TILES = 5  # the indoor temperature and values; 3 in a row
TILES = 6  # tiles on a grid page, 3 x 2; more slots go on a second part of the page
CLIMATE_ROWS = 3
ENTITY_ROWS = 8
WEATHER_DAYS = 5
DETAIL_BUTTONS = 6
QR_MAX = 200  # characters of the QR code (a Discovery screen accepts up to 230)
CHIPS = 7
CHIP_PLACES = CHIPS + 1  # one more for the Bluetooth icon
GRID_SLOTS = 8
UTILITY_GROUPS = 8  # utilities page: grid, 6 groups, home (as the integration's utilities settings)
GRAPH_POINTS = 288  # graph page: 24 hours of 5-minute means, one pixel each
GRAPH_H = 200
ALARM_MODES = 4  # mode buttons on the alarm page (e.g. away, home, night, disarm)
WAKEUP_ROWS = 3  # alarm clocks on one part of their page
WAKEUP_OPTIONS = 6  # rows of the light, music or curtains of an alarm clock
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
ICON_SHIELD = "\ue498"        # mdi:shield-outline
ICON_SHIELD_OFF = "\ue99d"    # mdi:shield-off
ICON_LOCK = "\ue33d"          # mdi:lock
ICON_NIGHT = "\ue593"         # mdi:weather-night
ICON_AIRPLANE = "\ue01c"      # mdi:airplane
ICON_CLOSE = "\ue155"          # mdi:close
ICON_MESSAGE = "\ue2fc"       # mdi:information-outline (the next four also in Icons44: messages)
ICON_WARNING = "\ue029"       # mdi:alert-outline
ICON_DOORBELL = "\ue09d"      # mdi:bell-ring
ICON_SIREN = "\ue78e"         # mdi:alarm-light
ICON_PLUS = "\ue414"           # mdi:plus
ICON_MINUS = "\ue373"          # mdi:minus
ICON_FLOW_IN = "\ue053"        # mdi:arrow-right (utilities: flowing in)
ICON_FLOW_OUT = "\ue04c"       # mdi:arrow-left (utilities: flowing out)
ICON_MUSIC = "\ue759"  # mdi:music
ICON_WIFI = "\ue5a8"  # mdi:wifi
ICON_WIFI_OFF = "\ue5a9"  # mdi:wifi-off
ICON_VOLUME = "\ue57d"  # mdi:volume-high
ICON_QRCODE = "\ue431"  # mdi:qrcode
ICON_BLUETOOTH = "\ue0ae"  # mdi:bluetooth
ICON_UP = "\ue05c"  # mdi:arrow-up (a screen; the next three also of the cover page)
ICON_DOWN = "\ue044"  # mdi:arrow-down
ICON_APART = "\ue84d"  # mdi:arrow-expand-horizontal (curtains)
ICON_TOGETHER = "\ue84b"  # mdi:arrow-collapse-horizontal
ICON_STOP = "\ue4da"  # mdi:stop
ICON_SKIP_PREV = "\ue4ad"  # mdi:skip-previous
ICON_SKIP_NEXT = "\ue4ac"  # mdi:skip-next


# Icons44 (messages), Icons48, Weather48, Weather96 (weather) and Icons64 (music) are left out: they hold only those icons, so the editor
# must not choose them
FONTS = ("Inter16", "Inter19", "Inter20", "Inter22", "Inter26", "Inter44", "Inter60", "Inter110", "Icons16", "Icons32",
         "JetBrainsMono12")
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


# Tiles, drawn by the firmware as rounded rectangles. The mockups are 480 px wide; here everything ends at x = 446,
# before the bezel. Home fills the lower row first.
HOME_TILE_W, HOME_TILE_H = 134, 59
HOME_TILE_AT = [(14 + n % 3 * 142, 246 - n // 3 * 67) for n in range(HOME_TILES)]
QR_AT = (298, 179)  # the QR code button: the sixth place, which no tile uses
NOTIFY_W = 326  # the title and the text of a message
QR_LABEL_X, QR_LABEL_W = 40, 90  # from the left of the button
TILE_W, TILE_H = 138, 131
TILE_AT = [(12 + n % 3 * 147, 33 + n // 3 * 142) for n in range(TILES)]


def toml_value(v: object) -> str:
    if isinstance(v, str):
        return '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
    return str(v)


class Page:
    def __init__(self, name: str) -> None:
        self.name = name
        self.components: list[dict[str, object]] = []
        self.sliding: list[str] = []  # the zone_code of a hotspot
        self.events: list[str] = []  # touch code of the hotspots, for the page's .nx file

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
            # A swipe may also start on the frame, so these areas reach the edge of the display
            limit = SCREEN_W if attrs["name"] in ("m_bg", "m_close", "m_saver", "p_wall") else USABLE_W
            assert x >= 0 and x + w <= limit, f"{key} reaches past x={limit}"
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
            lines += [f"{k} = {toml_value(v)}" for k, v in comp.items() if k != "drawn"]
            lines.append("")
        return "\n".join(lines)


    def hotspot(self, name: str, x: int, y: int, w: int, h: int, zones: tuple[int, int, int] | None = None,
                touch_id: int = 0, swipe: bool = True, wheel: int | str = 0, zone_code: list[str] | None = None) -> int:
        """An invisible touch area over what is drawn; a swipe that starts on it changes the page (ADR 0041).

        The display's code tells a swipe from a tap and sends the same touch message ESPHome knows (0x65), with
        SWIPE_LEFT or SWIPE_RIGHT as the component. `zones` is (first ID, number, width): the area then reports the
        ID of the zone that is touched, for the mode buttons, the volume bar and the slider of the details page. `touch_id` is reported instead of the
        component's own ID. Without `swipe` the finger may slide over it: those bars. With `wheel` it
        turns when the finger moves up or down: each WHEEL_PX reports that ID (up) or the next one (down). A
        name is a variable of the display with that ID, or 0. `zone_code` puts the zone in sys2 from the finger at tx, ty,
        and every other zone under the moving finger is reported too, as a press: the window of the cover page.

        On release this display only knows where the touch began (tch2), so a timer follows the finger (swipe_timer).
        """
        page_id = PAGE_IDS[self.name]
        cid = self.add(name=name, type="hotspot", x=x, y=y, w=w, h=h)
        cid = touch_id or cid
        c = self.components[-1]  # the HMI editor may have moved it
        if zone_code:
            down = ["  ty=tch1", *zone_code, f"  printh 65 {page_id:02x}", "  prints sys2,1", "  printh 01 ff ff ff"]
            send = [f"  printh 65 {page_id:02x}", "  prints sys2,1", "  printh 00 ff ff ff"]
            self.sliding = zone_code
        elif zones:
            first, count, width = zones
            clamp = [f"  if(sys2<{first})", "  {", f"    sys2={first}", "  }",
                     f"  if(sys2>{first + count - 1})", "  {", f"    sys2={first + count - 1}", "  }"]
            zone = [f"  sys2=tx-{c['x']}", f"  sys2=sys2/{width}", f"  sys2=sys2+{first}", *clamp,
                    f"  printh 65 {page_id:02x}", "  prints sys2,1"]
            down, send = [*zone, "  printh 01 ff ff ff"], [*zone, "  printh 00 ff ff ff"]
        else:
            down = [f"  printh 65 {page_id:02x} {cid:02x} 01 ff ff ff"]
            send = [f"  printh 65 {page_id:02x} {cid:02x} 00 ff ff ff"]
        self.events += [
            f"on {name}.down:", "  sys0=tch0", "  sys1=tch1", "  tx=tch0", f"  moved={0 if swipe else 2}",
            *([f"  wheel={wheel}"] if self.name in WHEEL_PAGES else []), "  tm_touch.en=1", *down,
            f"on {name}.up:", "  tm_touch.en=0",
            *(["  if(moved==0)", "  {", *["  " + line for line in send], "  }else if(moved!=3)", "  {",
               f"    printh 65 {page_id:02x} 00 00 ff ff ff", "  }"] if swipe else send),
        ]
        return cid

    def swipe_timer(self) -> None:
        """Follows the finger while a hotspot is touched: a swipe is reported as soon as it is long enough.

        `moved` is 0 for a tap, 1 when the finger moved up or down, 2 on an area where it may slide, 3 after a swipe,
        4 while it turns a number: then it may also drift to the side.
        `tx`, `ty` is where the finger is. Both are 0 without a touch, and it can end between reading the two: a tap
        would then be a swipe to the top. So y is read first, and a half touch is skipped.
        """
        page_id = PAGE_IDS[self.name]
        px = DIM_PX if self.name == "grid" else WHEEL_PX
        turning = ["      if(wheel>0)", "      {", "        moved=4",
                   *(["        sys1=ty"] if self.name == "grid" else []), "      }"]
        self.add(name="tm_touch", type="timer", tim=50, en=0)
        self.events += [
            "on tm_touch.timer:", "  ty=tch1", "  dx=tch0", "  if(dx>0&&ty>0)", "  {", "    tx=dx", "    dy=ty-sys1", "    if(dy<0)", "    {",
            "      dy=0-dy", "    }", "    dx=tx-sys0", f"    swipe={SWIPE_RIGHT}", "    if(dx<0)", "    {",
            "      dx=0-dx", f"      swipe={SWIPE_LEFT}", "    }",
            f"    if(moved<2&&dx>{SWIPE_PX}&&dx>dy)", "    {", "      moved=3", f"      printh 65 {page_id:02x}",
            "      prints swipe,1", "      printh 00 ff ff ff", "    }",
            f"    if(moved==0&&dy>{SWIPE_PX})", "    {", "      moved=1", *(turning if self.name in WHEEL_PAGES else []), "    }",
            "    dx=dx*2",  # clearly up or down, so that a slanting swipe to the side opens nothing
            f"    if(moved==1&&dy>{SWIPE_DOWN_PX}&&dy>dx)", "    {", "      moved=3", f"      swipe={SWIPE_UP}",
            "      if(ty>sys1)", "      {", f"        swipe={SWIPE_DOWN}", "      }",
            f"      printh 65 {page_id:02x}", "      prints swipe,1", "      printh 00 ff ff ff", "    }",
        ]
        if self.name in WHEEL_PAGES:
            self.events += [
                "    if(moved==4)", "    {",
                "      dx=sys1-ty", f"      while(dx>={px})", "      {", f"        dx=dx-{px}",
                f"        sys1=sys1-{px}", f"        printh 65 {page_id:02x}", "        prints wheel,1",
                "        printh 00 ff ff ff", "      }",
                "      dx=ty-sys1", "      swipe=wheel+1", f"      while(dx>={px})", "      {",
                f"        dx=dx-{px}", f"        sys1=sys1+{px}", f"        printh 65 {page_id:02x}",
                "        prints swipe,1", "        printh 00 ff ff ff", "      }",
                "    }",
            ]
        if self.sliding:
            self.events += ["    if(moved==2)", "    {", "      swipe=sys2", *["    " + line for line in self.sliding],
                            "      if(sys2!=swipe)", "      {", f"        printh 65 {page_id:02x}", "        prints sys2,1",
                            "        printh 01 ff ff ff", "      }", "    }"]
        self.events.append("  }")

    def wallpaper(self) -> None:
        """A picture behind everything, so add it first."""
        self.add(name="p_wall", type="picture", x=0, y=0, w=SCREEN_W, h=SCREEN_H, pic=BACKGROUNDS[0])

    @property
    def has_wallpaper(self) -> bool:
        return self.components[0]["name"] == "p_wall"

    def wallpaper_code(self) -> list[str]:
        """This display cannot put a text on a picture and on a colour in turn. With a picture the texts are therefore
        hidden, and the firmware draws them (`wall_text` in nspanel_custom.h)."""
        if not self.has_wallpaper:
            return []
        return [f"  if(wall<{len(BACKGROUNDS)})", "  {", "    p_wall.pic=wall",
                *[f"    vis {c['name']},0" for c in self.components if c["type"] == "text"],
                "  }else", "  {", "    vis p_wall,0", "  }"]

    def nx(self) -> str:
        return "\n".join([
            "// Generated by tools/gen_pages.py - do not edit by hand.",
            "// All logic lives in the firmware. The display only reports its page, touches and swipes.",
            f"on {self.name}.load:",
            "  // Before the page is painted: the theme's background, also under what the firmware draws",
            f"  {self.name}.bco=bgc",
            *[f"  {c['name']}.bco=bgc" for c in self.components
              if c["type"] == "text" and c.get("bco") == BG],
            *self.wallpaper_code(),
            f"on {self.name}.loadend:", "  sendme", *self.events, "",
        ])


# IDs in touch messages that are no component: a swipe, the zones of the mode buttons and the volume, and the touch
# areas that every page with swiping has (the whole page, and in the top bar: home, previous and next).
SWIPE_LEFT, SWIPE_RIGHT, SWIPE_DOWN, SWIPE_UP = 250, 251, 252, 253
TOP_CLOSE, TOP_BG, TOP_HOME, TOP_PREV, TOP_NEXT = 245, 246, 247, 248, 249
SWIPE_PX = 20
WHEEL_PAGES = ("timer", "wakeup", "grid")
WHEEL_PX = 12  # one hour, minute or second
DIM_PX = 4  # one step of a light's brightness, on a tile of the button pages
DIM_ZONE = 200  # two IDs for each tile: brighter and dimmer
WHEEL_HOUR, WHEEL_MINUTE, WHEEL_SECOND = 212, 214, 216  # finger up; the next ID is finger down
SWIPE_DOWN_PX = 60  # down and up open the thermostat and the settings: not by a tap that slides
MODE_ZONE, MODE_ZONES = 200, 12
SETTING_ZONE, SETTING_CELLS = 180, 8  # two IDs for each setting: less and more
VOLUME_ZONE, VOLUME_ZONES = 220, 21
COVER_ZONE, COVER_ZONES = 200, 21  # how far the window is covered, in steps of 5%
COVER_X, COVER_Y, COVER_W, COVER_H = 22, 48, 200, 240  # the glass of the window on the cover page
PAGE_IDS = {name: n for n, name in enumerate((
    "home", "grid", "notify", "boot", "entities", "weather", "clock", "details", "qrcode", "utilities", "graph",
    "timer", "alarm", "countdown", "thermostat", "diag", "media", "stopwatch",
    "wakeups", "wakeup", "wakeup_opt", "settings", "cover", "alarm_code"))}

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


def advances(font: str, count: int, first: int = 0x20) -> list[int]:
    """Width in pixels of the characters from `first` on, read from the .zi file."""
    data = (ROOT / f"hmi/src/nspanel_custom/fonts/{font}.zi").read_bytes()
    start = data.index(b"utf-8") + 5
    glyphs = struct.unpack_from("<I", data, 12)[0]
    widths = dict(struct.unpack_from("<HB", data, start + n * 10) for n in range(glyphs))
    assert 0x20 in widths and first in widths, f"{font}.zi has another format"
    return [widths.get(code, widths[0x20]) for code in range(first, first + count)]  # a missing one shows a space


def drawn(comp: dict[str, object]) -> dict[str, object]:
    """A component on a shape: the firmware sets its colours with the shape's state, not with the theme."""
    return {**comp, "drawn": True}


def top_bar(page: Page) -> None:
    """Title, page dots (drawn by the firmware) and Wi-Fi, as in the mockups; a cross to home on the other pages."""
    page.add(**text("t_top", 12, 6, 148 if page.name == "home" else 160, 20, "Inter16", MUTED, maxl=60))
    page.add(**text("i_wifi", 420 if page.name == "home" else 384, 6, 24, 20, "Icons16", MUTED, 1, "", 4))
    if page.name != "home":
        page.add(**text("i_close", 412, 0, 32, 32, "Icons32", FG, 1, ICON_CLOSE, 4))


def swipe_areas(page: Page, bar: bool = True) -> None:
    """Swiping on the whole page and the touches of the top bar.

    Call it after the texts and before what can be tapped: the display gives a touch only to the last component at
    that place, also when that is a text that does nothing with it.
    """
    page.hotspot("m_bg", 0, 0, SCREEN_W, SCREEN_H, touch_id=TOP_BG)
    if bar:
        page.hotspot("m_home", 0, 0, 150, 32, touch_id=TOP_HOME)
        page.hotspot("m_prev", 150, 0, 75, 32, touch_id=TOP_PREV)
        page.hotspot("m_next", 225, 0, 75, 32, touch_id=TOP_NEXT)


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
            role = BG_ROLES[str(bco)]
            if comp.get("drawn"):
                role = fg = "THEME_NONE"
            if comp.get("type") == "waveform":
                fg, pco = "THEME_NONE", FG  # its lines (pco0, gdc) are set by the firmware
            pressed = 1 if comp.get("type") == "button" else 0
            bco2, pco2 = comp.get("bco2", bco), comp.get("pco2", pco)
            rows.append(f'    {{{page_id}, "{comp["name"]}", {role}, {fg}, {pressed}, '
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


def wall_table(pages: list[Page]) -> list[str]:
    """C++: the background pictures, and the texts the firmware draws on them."""
    walls = [(n, page) for n, page in enumerate(pages) if page.has_wallpaper]
    return [
        "// Background pictures, in the order of their picture IDs; also the names of their themes.",
        "static const char *const BACKGROUNDS[] = {" + ", ".join(f'"{name}"' for name in BACKGROUNDS) + "};",
        "// The colours that suit them, for the screensaver: text, muted.",
        "static const uint16_t BACKGROUND_COLORS[][2] = {"
        + ", ".join("{" + ", ".join(str(rgb565(c)) for c in BACKGROUND_COLORS[name]) + "}" for name in BACKGROUNDS)
        + "};",
        "inline bool has_wallpaper(uint8_t page) { return "
        + " || ".join(f"page == {n}" for n, _ in walls) + "; }",
        "",
        "// The texts on those pages, from the back to the front.",
        "struct WallText {",
        "  uint8_t page;",
        "  const char *name;",
        "  uint16_t x, y, w, h;",
        "  uint8_t font, xcen;",
        "};",
        "static const WallText WALL_TEXTS[] = {",
        *[f'    {{{n}, "{c["name"]}", {c["x"]}, {c["y"]}, {c["w"]}, {c["h"]}, '
          f'{RESOURCES["fonts"].index(c["font"])}, {c["xcen"]}}},'
          for n, page in walls for c in page.components if c["type"] == "text"],
        "};",
        "",
    ]


def build() -> tuple[list[Page], list[str]]:
    defs: list[str] = []

    # ---- page 0: home (mockup 1): clock, weather, and the indoor temperature and values on tiles ----
    home = Page("home")
    home.wallpaper()
    top_bar(home)
    for n in range(1, CHIP_PLACES + 1):  # from the right; the firmware fills them without gaps
        home.add(**drawn(text(f"c{n}", 384 - (n - 1) * 32, 0, 32, 32, "Icons16", MUTED, 1, "", 4)))  # small as i_wifi
    home.add(**drawn(text("i_bt", 384, 0, 32, 32, "Icons16", MUTED, 1, "", 4)))  # in the place of c1
    home.add(**text("t_time", 18, 28, 290, 110, "Inter110", txt="00:00", maxl=8))
    home.add(**text("t_date", 14, 132, 230, 24, "Inter19", MUTED, maxl=40))
    home.add(**text("i_weather", 388, 48, 48, 48, "Icons48", ACCENT, 1, "", 8))
    home.add(**text("t_temp_out", 306, 104, 130, 44, "Inter44", FG, 2, "", 12))
    home.add(**text("t_status", 176, 150, 260, 18, "Inter16", MUTED, 2, "", 60))
    for n in range(1, HOME_TILES + 1):
        x, y = HOME_TILE_AT[n - 1]
        home.add(**drawn(text(f"v{n}l", x + 10, y + 6, HOME_TILE_W - 14, 18, "Inter16", MUTED, 0, "", 24)))
        home.add(**drawn(text(f"v{n}t", x + 10, y + 25, HOME_TILE_W - 14, 28, "Inter26", FG, 0, "", 16)))
    x, y = QR_AT
    home.add(**drawn(text("qr_icon", x + 4, y + 13, 34, 34, "Icons32", FG, 1, "", 4)))
    home.add(**drawn(text("qr_label", x + QR_LABEL_X, y + 18, QR_LABEL_W, 24, "Inter20", FG, 0, "", 64)))
    home.add(**drawn(text("t_hwl", 14, 314, 205, 4, "Inter16", FG, maxl=1)))
    home.add(**drawn(text("t_hwr", 227, 314, 205, 4, "Inter16", FG, maxl=1)))
    swipe_areas(home)
    h_clock = home.hotspot("m_clock", 12, 34, 290, 122)
    h_weather = home.hotspot("m_weather", 306, 34, 138, 134)
    value_ids = [home.hotspot(f"m_v{n}", *HOME_TILE_AT[n - 1], HOME_TILE_W, HOME_TILE_H)
                 for n in range(1, HOME_TILES + 1)]
    # Two halves: the alarm and the QR code, or one button on both (ADR 0056)
    half = HOME_TILE_W // 2
    h_left, h_right = (home.hotspot(name, QR_AT[0] + n * half, QR_AT[1], half, HOME_TILE_H)
                       for n, name in enumerate(("m_al", "m_qr")))

    # ---- page 1: grid (mockups 2 and 4): 6 tiles, filled per part of a button page by the firmware ----
    grid = Page("grid")
    grid.wallpaper()
    top_bar(grid)
    for n in range(1, TILES + 1):
        x, y = TILE_AT[n - 1]
        w = TILE_W - 24
        # Left aligned with a state line (lights), and centred (scenes); the firmware shows one of the two
        grid.add(**drawn(text(f"g{n}i", x + 10, y + 10, 34, 34, "Icons32", FG, 0, "", 4)))
        grid.add(**drawn(text(f"g{n}n", x + 12, y + 82, w, 22, "Inter20", FG, 0, "", 40)))
        grid.add(**drawn(text(f"g{n}s", x + 12, y + 104, w, 18, "Inter16", MUTED, 0, "", 40)))
        grid.add(**drawn(text(f"g{n}j", x + 12, y + 34, w, 34, "Icons32", FG, 1, "", 4)))
        grid.add(**drawn(text(f"g{n}m", x + 12, y + 74, w, 22, "Inter20", FG, 1, "", 40)))
        grid.add(**drawn(text(f"g{n}k", x + 12, y + 96, w, 18, "Inter16", MUTED, 1, "", 40)))
    swipe_areas(grid)
    tile_ids = [grid.hotspot(f"m_g{n}", *TILE_AT[n - 1], TILE_W, TILE_H, wheel=f"dt{n}") for n in range(1, TILES + 1)]

    # ---- page 2: notification (ADR 0063); the ring, the bar of the time left and the buttons are drawn by the firmware ----
    notify = Page("notify")
    notify.add(**text("t_nkind", 12, 6, 160, 20, "Inter16", MUTED, maxl=60))
    notify.add(**text("t_ncount", 180, 6, 88, 20, "Inter16", MUTED, 1, "", 8))
    notify.add(**text("t_ntime", 270, 6, 166, 20, "Inter16", MUTED, 2, "", 40))
    notify.add(**drawn(text("i_nlevel", 31, 67, 46, 46, "Icons44", FG, 1, "", 4)))
    notify.add(**text("t_ntitle", 114, 46, NOTIFY_W, 34, "Inter26", maxl=255))
    notify.add(**drawn(text("t_ntext", 114, 84, NOTIFY_W, 144, "Inter19", MUTED, maxl=255, wrap=True)))
    # Without an action OK is as wide as both: the firmware takes the right half for OK then
    n_ok = notify.hotspot("m_nok", 8, 246, 216, 66, swipe=False)
    n_action = notify.hotspot("m_naction", 224, 246, 216, 66, swipe=False)

    # ---- page 3: boot (the display starts here; program.nx opens it by name) ----
    # Mockup 11 "Classic" at 480x320: header with step and percentage, a bar of 6 steps, then two boxes with an
    # accent border: 9 device facts on the left, the last 14 log lines in ESPHome style on the right.
    boot = Page("boot")
    boot.add(**text("t_btitle", 12, 2, 300, 28, "Inter22", txt="Starting up", maxl=24))
    boot.add(**text("t_bpct", 330, 2, 108, 28, "Inter22", ACCENT, 2, "0%", 5))
    boot.add(**text("t_bsub", 12, 30, 426, 18, "Inter16", MUTED, txt="NSPanel", maxl=60))
    for n in range(1, BOOT_STEPS + 1):
        boot.add(**text(f"t_bstep{n}", 12 + (n - 1) * 72, 52, 69, 5, "Inter16", FG, maxl=1, bco=NAV))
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
    top_bar(ents)
    row_at = [(12 + n % 2 * 216, 40 + n // 2 * 69) for n in range(ENTITY_ROWS)]
    for n, (x, y) in enumerate(row_at, 1):
        ents.add(**text(f"e{n}i", x, y, 40, 64, "Icons32", FG, 1, "", 4, bco=TILE))
        ents.add(**text(f"e{n}n", x + 40, y, 170, 28, "Inter16", MUTED, 0, "", 40, bco=TILE))
        ents.add(**text(f"e{n}v", x + 40, y + 28, 170, 36, "Inter22", FG, 0, "", 30, bco=TILE))
    swipe_areas(ents)
    row_ids = [ents.hotspot(f"m_e{n}", x, y, 210, 64) for n, (x, y) in enumerate(row_at, 1)]

    # ---- page 5: weather (ADR 0061): now, and 5 days ----
    # The firmware draws the icons in layers of colour in the places of i_now and w1i to w5i
    weather = Page("weather")
    top_bar(weather)
    weather.add(**drawn(text("i_now", 12, 40, 96, 96, "Weather96", FG, 1, "", 4)))
    weather.add(**text("t_state", 120, 52, 186, 32, "Inter22", FG, 0, "", 40))
    weather.add(**text("t_source", 120, 86, 186, 22, "Inter16", MUTED, 0, "", 40))
    weather.add(**text("t_now", 306, 44, 132, 48, "Inter44", FG, 2, "", 16))
    weather.add(**text("t_range", 306, 94, 132, 24, "Inter19", MUTED, 2, "", 24))
    for n in range(1, WEATHER_DAYS + 1):
        x = 12 + (n - 1) * 86
        weather.add(**text(f"w{n}d", x, 154, 82, 22, "Inter19", FG, 1, "", 12))
        weather.add(**drawn(text(f"w{n}i", x + 17, 180, 48, 48, "Weather48", FG, 1, "", 4)))
        weather.add(**text(f"w{n}h", x, 231, 82, 28, "Inter22", FG, 1, "", 10))
        weather.add(**text(f"w{n}l", x, 259, 82, 24, "Inter19", MUTED, 1, "", 10))
        weather.add(**text(f"w{n}p", x, 285, 82, 22, "Inter16", MUTED, 1, "", 10))
    weather_places = [c for c in weather.components if str(c.get("font")).startswith("Weather")]
    swipe_areas(weather)

    # ---- page 6: the screensaver, drawn by the firmware (draw_saver, ADR 0055); any touch ends it ----
    clock = Page("clock")
    k_touch = clock.hotspot("m_saver", 0, 0, SCREEN_W, SCREEN_H, swipe=False)

    # ---- page 7: details of one entity: icon, state, info and up to 6 control buttons the integration defines ----
    det = Page("details")
    det.add(**text("t_dtitle", 15, 4, 423, 36, "Inter26", maxl=40))
    det.add(**text("i_dicon", 12, 44, 64, 64, "Icons32", FG, 1, "", 4))
    det.add(**text("t_dstate", 84, 46, 354, 36, "Inter26", FG, 0, "", 30))
    det.add(**text("t_dinfo", 84, 84, 354, 48, "Inter16", MUTED, 0, "", 120, wrap=True))
    swipe_areas(det, bar=False)
    det_ids = []
    for n in range(1, DETAIL_BUTTONS + 1):
        x = 12 + (n - 1) * 72
        icon = det.add(**button(f"d{n}i", x, 140, 66, 64, "Icons32", ""))
        label = det.add(**text(f"d{n}l", x, 204, 66, 26, "Inter16", MUTED, 1, "", 12, touch=True, bco=TILE))
        det_ids.append((icon, label))
    det.add(**text("t_dsl", 15, 240, 100, 26, "Inter16", MUTED, 0, "", 20))
    det.add(**text("t_dsv", 380, 240, 58, 26, "Inter16", FG, 2, "", 5))
    det.hotspot("m_dslide", 118, 233, 252, 39, (VOLUME_ZONE, VOLUME_ZONES, 252 // VOLUME_ZONES), swipe=False)
    d_back = det.add(**button("b_dback", 121, 274, 208, 44, "Icons32", ICON_PREV, bco=NAV))
    # Above the hardware buttons: minus and plus while those change the slider (firmware ADR 0060)
    det.add(**text("t_dminus", 15, 274, 100, 44, "Icons32", FG, 1, "", 4))
    det.add(**text("t_dplus", 335, 274, 100, 44, "Icons32", FG, 1, "", 4))

    # ---- page 8: QR code (e.g. guest Wi-Fi): title, the code and a line of text; in the page ring ----
    qr = Page("qrcode")
    top_bar(qr)
    qr.add(name="q_code", type="qr-code", x=107, y=40, w=236, h=236, sta=1, bco="#ffffff", pco="#000000", txt="",
           txt_maxl=QR_MAX)
    qr.add(**text("t_qtext", 15, 284, 423, 26, "Inter16", MUTED, 1, "", 60))
    swipe_areas(qr)

    # ---- page 9: utilities (energy dashboard): 8 groups with icon, label, two values and a flow arrow ----
    util = Page("utilities")
    top_bar(util)
    for n in range(1, UTILITY_GROUPS + 1):
        x, y = 12 + (n - 1) % 4 * 108, 40 + (n - 1) // 4 * 138
        util.add(**text(f"u{n}i", x, y, 52, 50, "Icons32", FG, 1, "", 4, bco=TILE))
        util.add(**text(f"u{n}f", x + 52, y, 50, 50, "Icons32", MUTED, 1, "", 4, bco=TILE))
        util.add(**text(f"u{n}l", x, y + 50, 102, 26, "Inter16", MUTED, 1, "", 20, bco=TILE))
        util.add(**text(f"u{n}a", x, y + 76, 102, 30, "Inter22", FG, 1, "", 16, bco=TILE))
        util.add(**text(f"u{n}b", x, y + 106, 102, 27, "Inter16", MUTED, 1, "", 16, bco=TILE))
    swipe_areas(util)

    # ---- page 10: graph of a home value: the last 24 hours, with the value now, highest, lowest and mean ----
    graph = Page("graph")
    graph.add(**text("i_gicon", 12, 4, 40, 36, "Icons32", FG, 1, "", 4))
    graph.add(**text("t_gtitle", 54, 4, 384, 36, "Inter26", maxl=40))
    wave = graph.add(name="g_wave", type="waveform", x=12, y=46, w=GRAPH_POINTS, h=GRAPH_H, sta=1, bco=TILE,
                     gdc=rgb565(NAV), gdw=48, gdh=50, ch=1, dir=0, pco0=rgb565(ACCENT))
    graph.add(**text("t_gfrom", 12, 248, 100, 22, "Inter16", MUTED, 0, "-24 h", 12))
    graph.add(**text("t_gto", 200, 248, 100, 22, "Inter16", MUTED, 2, "now", 12))
    graph.add(**text("t_gnow", 310, 46, 128, 40, "Inter26", FG, 2, "", 20, bco=TILE))
    for n, (name, label) in enumerate((("t_gmax", "Highest"), ("t_gmin", "Lowest"), ("t_gavg", "Mean"))):
        y = 92 + n * 52
        graph.add(**text(f"{name}l", 310, y, 128, 22, "Inter16", MUTED, 2, label, 12, bco=TILE))
        graph.add(**text(name, 310, y + 22, 128, 26, "Inter22", FG, 2, "", 20, bco=TILE))
    swipe_areas(graph, bar=False)
    gr_back = graph.add(**button("b_gback", 15, 274, 420, 44, "Icons32", ICON_PREV, bco=NAV))

    touch: list[tuple[str, int]] = []  # (constant name, component ID) of the touch areas of pages 11-15

    # ---- page 11: kitchen timer: runs on the panel, the buzzer sounds at zero ----
    tmr = Page("timer")
    top_bar(tmr)
    # Hours, minutes and seconds as wheels: the numbers beside the chosen one stand above and below it
    wheels = (("t_th", 12, 125, WHEEL_HOUR), ("t_tm", 157, 125, WHEEL_MINUTE), ("t_ts", 302, 135, WHEEL_SECOND))
    for name, x, w, _ in wheels:
        tmr.add(**text(f"{name}0", x, 36, w, 50, "Inter44", MUTED, 1, "", 4))
        tmr.add(**text(name, x, 90, w, 70, "Inter60", FG, 1, "00", 4))
        tmr.add(**text(f"{name}2", x, 164, w, 50, "Inter44", MUTED, 1, "", 4))
    tmr.add(**text("t_tc1", 137, 90, 20, 70, "Inter60", FG, 1, ":", 4))
    tmr.add(**text("t_tc2", 282, 90, 20, 70, "Inter60", FG, 1, ":", 4))
    swipe_areas(tmr)
    for name, x, w, wheel in wheels:  # a tap on the number above or below picks it
        tmr.hotspot(f"m{name[1:]}0", x, 34, w, 54, touch_id=wheel + 1, wheel=wheel)
        tmr.hotspot(f"m{name[1:]}", x, 88, w, 76, wheel=wheel)
        tmr.hotspot(f"m{name[1:]}2", x, 164, w, 54, touch_id=wheel, wheel=wheel)
    touch.append(("TIMER_START", tmr.add(**button("b_tstart", 12, 226, 209, 82, "Icons32", ICON_PLAY))))
    touch.append(("TIMER_RESET", tmr.add(**button("b_treset", 228, 226, 209, 82, "Icons32", ICON_RESTART))))

    # ---- page 17: stopwatch ----
    stopw = Page("stopwatch")
    top_bar(stopw)
    # The hundredths apart: only they are painted again all the time, and the seconds do not move with their width
    stopw.add(**text("t_stime", 12, 72, 250, 90, "Inter60", FG, 2, "00:00", 12))
    stopw.add(**text("t_shund", 262, 78, 100, 84, "Inter44", MUTED, 0, "", 4))
    stopw.add(**text("t_sstate", 12, 170, 425, 30, "Inter22", MUTED, 1, "", 40))
    swipe_areas(stopw)
    touch.append(("STOPWATCH_START", stopw.add(**button("b_sstart", 12, 226, 209, 82, "Icons32", ICON_PLAY))))
    touch.append(("STOPWATCH_RESET", stopw.add(**button("b_sreset", 228, 226, 209, 82, "Icons32", ICON_RESTART))))

    # ---- page 18: the room's alarm clocks (ADR 0045); "alarm" is the alarm panel, so these are called wakeups ----
    wake = Page("wakeups")
    top_bar(wake)
    for n in range(1, WAKEUP_ROWS + 1):
        y = 38 + (n - 1) * 68
        wake.add(**text(f"w{n}b", 12, y, 330, 60, "Inter16", FG, bco=TILE, maxl=1))
        wake.add(**drawn(text(f"w{n}t", 22, y + 6, 122, 48, "Inter44", FG, 0, "", 8, bco=TILE)))
        wake.add(**drawn(text(f"w{n}n", 150, y + 8, 188, 24, "Inter20", FG, 0, "", 40, bco=TILE)))
        wake.add(**text(f"w{n}d", 150, y + 33, 188, 20, "Inter16", MUTED, 0, "", 60, bco=TILE))
    swipe_areas(wake)
    for n in range(1, WAKEUP_ROWS + 1):
        y = 38 + (n - 1) * 68
        touch.append((f"WAKEUP_ROW{n}", wake.hotspot(f"m_w{n}", 12, y, 330, 60)))
        touch.append((f"WAKEUP_ON{n}", wake.add(**drawn(button(f"b_w{n}", 350, y, 87, 60, "Inter20", "", 12)))))
    touch.append(("WAKEUP_NEW", wake.add(**button("b_wnew", 12, 246, 425, 62, "Inter20", "", 30))))

    # ---- page 19: one alarm clock: time, days, on, once, and the way to its light, music and curtains ----
    wedit = Page("wakeup")
    wedit.add(**text("t_wtitle", 12, 6, 425, 20, "Inter16", MUTED, maxl=60))
    # The wheels of the timer page, lower
    wheels = (("t_wh", 12, WHEEL_HOUR), ("t_wm", 157, WHEEL_MINUTE))
    for name, x, _ in wheels:
        wedit.add(**text(f"{name}0", x, 34, 125, 32, "Inter26", MUTED, 1, "", 4))
        wedit.add(**text(name, x, 68, 125, 64, "Inter60", FG, 1, "00", 4))
        wedit.add(**text(f"{name}2", x, 134, 125, 32, "Inter26", MUTED, 1, "", 4))
    wedit.add(**text("t_wc", 137, 68, 20, 64, "Inter60", FG, 1, ":", 4))
    for name, x, wheel in wheels:
        wedit.hotspot(f"m{name[1:]}0", x, 28, 125, 40, touch_id=wheel + 1, wheel=wheel)
        wedit.hotspot(f"m{name[1:]}", x, 68, 125, 64, wheel=wheel)
        wedit.hotspot(f"m{name[1:]}2", x, 132, 125, 40, touch_id=wheel, wheel=wheel)
    touch.append(("WAKEUP_ENABLED", wedit.add(**drawn(button("b_won", 302, 32, 135, 64, "Inter20", "", 12)))))
    touch.append(("WAKEUP_ONCE", wedit.add(**drawn(button("b_wonce", 302, 104, 135, 64, "Inter20", "", 16)))))
    for n in range(7):  # Monday first
        cid = wedit.add(**drawn(button(f"b_wd{n}", 12 + n * 61, 176, 59, 40, "Inter16", "", 4)))
        touch.append((f"WAKEUP_DAY{n}", cid))
    for n, name in enumerate(("LIGHT", "MUSIC", "COVERS")):
        cid = wedit.add(**button(f"b_wo{n}", 12 + n * 143, 224, 139, 40, "Inter16", "", 20))
        touch.append((f"WAKEUP_{name}", cid))
    touch.append(("WAKEUP_CANCEL", wedit.add(**button("b_wcancel", 12, 272, 209, 40, "Inter20", "", 20))))
    touch.append(("WAKEUP_SAVE", wedit.add(**drawn(button("b_wsave", 228, 272, 209, 40, "Inter20", "", 20)))))

    # ---- page 20: the light, music or curtains of an alarm clock: 6 rows, filled by the integration ----
    wopt = Page("wakeup_opt")
    wopt.add(**text("t_otitle", 12, 6, 425, 20, "Inter16", MUTED, maxl=60))
    for n in range(1, WAKEUP_OPTIONS + 1):
        x, y = 12 + (n - 1) % 2 * 216, 38 + (n - 1) // 2 * 69
        wopt.add(**text(f"o{n}b", x, y, 210, 64, "Inter16", FG, bco=TILE, maxl=1))
        wopt.add(**text(f"o{n}l", x + 10, y + 7, 196, 20, "Inter16", MUTED, 0, "", 40, bco=TILE))
        wopt.add(**drawn(text(f"o{n}v", x + 10, y + 29, 196, 28, "Inter22", FG, 0, "", 40, bco=TILE)))
    for n in range(1, WAKEUP_OPTIONS + 1):
        x, y = 12 + (n - 1) % 2 * 216, 38 + (n - 1) // 2 * 69
        touch.append((f"WAKEUP_OPTION{n}", wopt.hotspot(f"m_o{n}", x, y, 210, 64)))
    touch.append(("WAKEUP_BACK", wopt.add(**button("b_oback", 12, 252, 425, 56, "Icons32", ICON_PREV, bco=NAV))))

    # ---- page 12: alarm: state and a bar with the modes, both drawn by the firmware (ADR 0053) ----
    alarm = Page("alarm")
    top_bar(alarm)
    alarm.add(**drawn(text("i_astate", 39, 87, 34, 34, "Icons32", FG, 1, "", 4)))
    alarm.add(**text("t_astate", 112, 72, 330, 34, "Inter26", FG, 0, "", 60))
    alarm.add(**text("t_ainfo", 112, 108, 330, 24, "Inter19", MUTED, 0, "", 80))
    swipe_areas(alarm)
    alarm.hotspot("m_amodes", 12, 184, 432, 116, (MODE_ZONE, MODE_ZONES, 432 // MODE_ZONES))

    # ---- page 23: the code for a mode of the alarm (checked by Home Assistant, never on the panel; mockup 10) ----
    acode = Page("alarm_code")
    top_bar(acode)
    acode.add(**drawn(text("i_cmode", 23, 47, 34, 34, "Icons32", FG, 1, "", 4)))
    acode.add(**text("t_cmode", 12, 98, 232, 30, "Inter26", FG, 0, "", 60))
    acode.add(**text("t_cinfo", 12, 130, 232, 20, "Inter16", MUTED, 0, "", 80))
    acode.add(**drawn(text("i_cback", 109, 263, 34, 34, "Icons32", FG, 1, ICON_PREV, 4)))
    keys = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "del", "0", "ok"]
    key_at = [(250 + n % 3 * 66, 52 + n // 3 * 64) for n in range(len(keys))]
    for key, (x, y) in zip(keys, key_at):
        label = {"del": ICON_BACKSPACE, "ok": ICON_CHECK}.get(key, key)
        font = "Icons32" if key in ("del", "ok") else "Inter26"
        acode.add(**drawn(text(f"t_k{key}", x + 12, y + 11, 34, 34, font, FG, 1, label, 4)))
    swipe_areas(acode)
    for key, (x, y) in zip(keys, key_at):  # no swipe: with quick typing a finger slides
        touch.append((f"ALARM_KEY_{key.upper()}", acode.hotspot(f"m_k{key}", x - 4, y - 4, 66, 64, swipe=False)))
    touch.append(("ALARM_CODE_BACK", acode.hotspot("m_cback", 8, 248, 236, 60)))

    # ---- page 13: countdown (alarm arming, exit delay): runs on the panel; "Use panel" hides it ----
    cd = Page("countdown")
    cd.add(**text("t_ctitle", 15, 10, 423, 36, "Inter26", FG, 1, "", 40))
    cd.add(**text("t_cnum", 15, 56, 423, 110, "Inter60", ACCENT, 1, "", 6))
    cd.add(**text("t_csub", 15, 170, 423, 30, "Inter22", MUTED, 1, "", 60))
    touch.append(("COUNTDOWN_USE", cd.add(**button("b_cuse", 15, 220, 207, 90, "Inter22", "Use panel", 16))))
    touch.append(("COUNTDOWN_ALARM", cd.add(**button("b_calarm", 228, 220, 207, 90, "Inter22", "Disarm", 16))))

    # ---- page 14: climate (mockup 3): the panel's own thermostat, or a climate entity of Home Assistant ----
    # The arc, the buttons' shapes and the mode buttons (1 to 4) are drawn by the firmware.
    th = Page("thermostat")
    top_bar(th)
    th.add(**text("t_hlabel", 68, 120, 100, 18, "Inter16", MUTED, 1, "", 20))
    th.add(**text("t_hset", 43, 139, 150, 60, "Inter60", FG, 1, "", 10))
    th.add(**text("t_hnow", 58, 195, 120, 18, "Inter16", MUTED, 1, "", 24))
    th.add(**drawn(text("t_hminus", 266, 87, 40, 34, "Icons32", FG, 1, "", 4)))
    th.add(**drawn(text("t_hplus", 374, 87, 40, 34, "Icons32", FG, 1, "", 4)))
    for n in range(1, CLIMATE_ROWS + 1):
        th.add(**text(f"t_hr{n}l", 236, 202 + (n - 1) * 22, 84, 20, "Inter16", MUTED, 0, "", 24))
        th.add(**text(f"t_hr{n}v", 320, 202 + (n - 1) * 22, 124, 20, "Inter16", FG, 2, "", 32))
    swipe_areas(th)
    touch.append(("CLIMATE_DOWN", th.hotspot("m_hdown", 236, 75, 99, 56)))
    touch.append(("CLIMATE_UP", th.hotspot("m_hup", 345, 75, 99, 56)))
    th.hotspot("m_hmodes", 238, 143, 204, 48, (MODE_ZONE, MODE_ZONES, 204 // MODE_ZONES))

    # ---- page 15: diagnostics: 14 facts in 2 columns; opened by holding the clock on home ----
    diag = Page("diag")
    diag.add(**text("t_xtitle", 15, 4, 423, 36, "Inter26", txt="Diagnostics", maxl=40))
    for n in range(1, DIAG_ROWS + 1):
        x, y = 12 + (n - 1) // 7 * 216, 44 + (n - 1) % 7 * 32
        diag.add(**text(f"t_xk{n}", x, y, 84, 30, MONO, MUTED, 0, "", 16, bco=TILE))
        diag.add(**text(f"t_xv{n}", x + 84, y, 126, 30, MONO, FG, 2, "", 24, bco=TILE))
    touch.append(("DIAG_HOME", diag.add(**button("b_xhome", 15, 274, 420, 44, "Icons32", ICON_HOME, bco=NAV))))

    # ---- page 16: media player (mockup 5); circles and bars are drawn by the firmware ----
    media = Page("media")
    top_bar(media)
    media.add(**drawn(text("i_mart", 40, 57, 68, 68, "Icons64", FG, 1, ICON_MUSIC, 4)))
    media.add(**text("t_msource", 146, 56, 298, 18, "Inter16", MUTED, 0, "", 60))
    media.add(**text("t_mtitle", 146, 77, 298, 28, "Inter26", FG, 0, "", 80))
    media.add(**text("t_martist", 146, 107, 298, 20, "Inter16", MUTED, 0, "", 80))
    media.add(**text("t_mpos", 16, 193, 100, 18, "Inter16", MUTED, 0, "", 10))
    media.add(**text("t_mlen", 344, 193, 100, 18, "Inter16", MUTED, 2, "", 10))
    media.add(**drawn(text("i_mprev", 25, 258, 34, 34, "Icons32", FG, 1, ICON_SKIP_PREV, 4)))
    media.add(**drawn(text("i_mplay", 93, 258, 34, 34, "Icons32", FG, 1, ICON_PLAY, 4)))
    media.add(**drawn(text("i_mnext", 161, 258, 34, 34, "Icons32", FG, 1, ICON_SKIP_NEXT, 4)))
    media.add(**text("i_mvol", 218, 265, 24, 20, "Icons16", MUTED, 1, ICON_VOLUME, 4))
    media.add(**text("t_mvol", 414, 266, 32, 18, "Inter16", MUTED, 2, "", 4))
    swipe_areas(media)
    touch.append(("MEDIA_PREV", media.hotspot("m_mprev", 14, 245, 56, 60)))
    touch.append(("MEDIA_PLAY", media.hotspot("m_mplay", 78, 243, 64, 64)))
    touch.append(("MEDIA_NEXT", media.hotspot("m_mnext", 150, 245, 56, 60)))
    media.hotspot("m_mvol", 243, 250, 168, 50, (VOLUME_ZONE, VOLUME_ZONES, 168 // VOLUME_ZONES), swipe=False)

    # ---- page 21: the panel's own settings; opened by moving a finger up ----
    pset = Page("settings")
    top_bar(pset)
    cells = [(12 + n // 4 * 222, 38 + n % 4 * 70) for n in range(SETTING_CELLS)]
    for n, (x, y) in enumerate(cells):
        pset.add(**text(f"t_nl{n}", x, y, 210, 18, "Inter16", MUTED, 0, "", 40))
        pset.add(**text(f"t_nm{n}", x, y + 20, 56, 42, "Icons32", FG, 1, ICON_MINUS, 4, bco=TILE))
        pset.add(**text(f"t_nv{n}", x + 58, y + 20, 94, 42, "Inter20", FG, 1, "", 30))
        pset.add(**text(f"t_np{n}", x + 154, y + 20, 56, 42, "Icons32", FG, 1, ICON_PLUS, 4, bco=TILE))
    swipe_areas(pset)
    for n, (x, y) in enumerate(cells):
        pset.hotspot(f"m_nm{n}", x, y + 12, 76, 56, touch_id=SETTING_ZONE + 2 * n)
        pset.hotspot(f"m_np{n}", x + 134, y + 12, 76, 56, touch_id=SETTING_ZONE + 2 * n + 1)

    # ---- page 22: a curtain, screen or awning: a window drawn by the firmware, on which the finger moves it ----
    cov = Page("cover")
    top_bar(cov)
    cov.add(**text("t_cpos", 246, 36, 198, 44, "Inter44", FG, 0, "", 8))
    cov.add(**text("t_cstate", 248, 80, 196, 20, "Inter16", MUTED, 0, "", 40))
    rows = [(n, 104 + n * 66) for n in range(3)]
    for n, y in rows:
        cov.add(**drawn(text(f"i_c{n}", 262, y + 13, 34, 34, "Icons32", FG, 1, "", 4)))
        cov.add(**drawn(text(f"t_c{n}", 306, y + 19, 130, 24, "Inter20", FG, 0, "", 20)))
    swipe_areas(cov)
    for (n, y), name in zip(rows, ("TOP", "MIDDLE", "BOTTOM")):
        touch.append((f"COVER_{name}", cov.hotspot(f"m_c{n}", 248, y, 196, 60)))
    last, step = COVER_ZONE + COVER_ZONES - 1, COVER_H // (COVER_ZONES - 1)
    cov.hotspot("m_cwin", 12, 38, 220, 260, swipe=False, zone_code=[
        "  if(cside==0)", "  {", f"    sys2=ty-{COVER_Y - step // 2}", f"    sys2=sys2/{step}", "  }else", "  {",
        f"    sys2=tx-{COVER_X + COVER_W // 2}", "    if(sys2<0)", "    {", "      sys2=0-sys2", "    }",
        f"    sys2={COVER_W // 2 + 2}-sys2", f"    sys2=sys2/{COVER_W // 2 // (COVER_ZONES - 1)}", "  }",
        f"  sys2=sys2+{COVER_ZONE}", f"  if(sys2<{COVER_ZONE})", "  {", f"    sys2={COVER_ZONE}", "  }",
        f"  if(sys2>{last})", "  {", f"    sys2={last}", "  }"])

    pages = [home, grid, notify, boot, ents, weather, clock, det, qr, util, graph, tmr, alarm, cd, th, diag, media, stopw, wake,
             wedit, wopt, pset, cov, acode]
    for page in pages:
        if page.name != "home" and any(c["name"] == "m_home" for c in page.components):
            # Larger than the cross, up to the frame and over the top of what is below it: a corner is hard to hit
            page.hotspot("m_close", 376, 0, SCREEN_W - 376, 48, touch_id=TOP_CLOSE)
        if any(c["type"] == "hotspot" for c in page.components):
            page.swipe_timer()
    assert [p.name for p in pages] == list(PAGE_IDS)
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
        "static const uint8_t PAGE_MEDIA = 16;",
        "static const uint8_t PAGE_STOPWATCH = 17;",
        "static const uint8_t PAGE_WAKEUPS = 18;",
        "static const uint8_t PAGE_WAKEUP = 19;",
        "static const uint8_t PAGE_WAKEUP_OPT = 20;",
        "static const uint8_t PAGE_SETTINGS = 21;",
        "static const uint8_t PAGE_COVER = 22;",
        "static const uint8_t PAGE_ALARM_CODE = 23;",
        "",
        "// Shapes the firmware draws under the components (x, y).",
        "struct Point { uint16_t x, y; };",
        f"static const uint8_t HOME_TILES = {HOME_TILES};",
        f"static const uint16_t HOME_TILE_W = {HOME_TILE_W}, HOME_TILE_H = {HOME_TILE_H};",
        "static const Point HOME_TILE_AT[] = {" + ", ".join(f"{{{x}, {y}}}" for x, y in HOME_TILE_AT) + "};",
        f"static const Point QR_AT = {{{QR_AT[0]}, {QR_AT[1]}}};",
        f"static const int QR_LABEL_W = {QR_LABEL_W};",
        f"static const int ELLIPSIS_W = {advances('Inter20', 1, 0x2026)[0]};  // in Inter20",
        f"static const int NOTIFY_W = {NOTIFY_W}, ELLIPSIS26_W = {advances('Inter26', 1, 0x2026)[0]};",
        f"static const uint8_t INTER19_WIDTH[] = {{{', '.join(map(str, advances('Inter19', 0x160)))}}};  // from U+0020",
        f"static const uint8_t INTER26_WIDTH[] = {{{', '.join(map(str, advances('Inter26', 0x160)))}}};  // from U+0020",
        f"static const uint8_t INTER20_WIDTH[] = {{{', '.join(map(str, advances('Inter20', 0x160)))}}};  // from U+0020",
        f"static const uint8_t TILES = {TILES};",
        f"static const uint16_t TILE_W = {TILE_W}, TILE_H = {TILE_H};",
        "static const Point TILE_AT[] = {" + ", ".join(f"{{{x}, {y}}}" for x, y in TILE_AT) + "};",
        f"static const uint8_t CLIMATE_ROWS = {CLIMATE_ROWS};",
        "",
        "// Touches that are no component: swipes, and zones of the mode buttons and the volume bar.",
        f"static const uint8_t SWIPE_LEFT = {SWIPE_LEFT}, SWIPE_RIGHT = {SWIPE_RIGHT};",
        f"static const uint8_t WHEEL_HOUR = {WHEEL_HOUR}, WHEEL_MINUTE = {WHEEL_MINUTE}, WHEEL_SECOND = {WHEEL_SECOND};",
        f"static const uint8_t DIM_ZONE = {DIM_ZONE};",
        f"static const uint8_t SWIPE_DOWN = {SWIPE_DOWN}, SWIPE_UP = {SWIPE_UP};",
        f"static const uint8_t SETTING_ZONE = {SETTING_ZONE}, SETTING_CELLS = {SETTING_CELLS};",
        f"static const uint8_t MODE_ZONE = {MODE_ZONE}, MODE_ZONES = {MODE_ZONES};",
        f"static const uint8_t VOLUME_ZONE = {VOLUME_ZONE}, VOLUME_ZONES = {VOLUME_ZONES};",
        f"static const uint8_t COVER_ZONE = {COVER_ZONE}, COVER_ZONES = {COVER_ZONES};",
        f"static const int COVER_X = {COVER_X}, COVER_Y = {COVER_Y}, COVER_W = {COVER_W}, COVER_H = {COVER_H};",
        "",
        f"static const uint8_t ALARM_MODES = {ALARM_MODES};",
        f"static const uint8_t DIAG_ROWS = {DIAG_ROWS};",
        f"static const uint8_t WAKEUP_ROWS = {WAKEUP_ROWS};",
        f"static const uint8_t WAKEUP_OPTIONS = {WAKEUP_OPTIONS};",
        f"static const char *const ICON_PLAY = {cpp_string(ICON_PLAY)};",
        f"static const char *const ICON_PAUSE = {cpp_string(ICON_PAUSE)};",
        *[f"static const char *const {name} = {cpp_string(globals()[name])};"
          for name in ("ICON_CLOSE", "ICON_CHECK", "ICON_BACKSPACE", "ICON_SHIELD", "ICON_SHIELD_OFF", "ICON_LOCK", "ICON_HOME", "ICON_NIGHT", "ICON_AIRPLANE",
                       "ICON_MESSAGE", "ICON_WARNING", "ICON_DOORBELL", "ICON_SIREN",
                       "ICON_PREV", "ICON_MINUS", "ICON_PLUS", "ICON_WIFI", "ICON_WIFI_OFF", "ICON_MUSIC", "ICON_VOLUME", "ICON_QRCODE", "ICON_BLUETOOTH", "ICON_UP", "ICON_DOWN", "ICON_APART",
                       "ICON_TOGETHER", "ICON_STOP", "ICON_SKIP_PREV",
                       "ICON_SKIP_NEXT")],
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
        f"static const uint8_t CHIPS = {CHIPS}, CHIP_PLACES = {CHIP_PLACES};",
        "",
        "// Component IDs that report touches.",
        "// The top bar: the same on every page that has it.",
        f"static const uint8_t TOP_HOME = {TOP_HOME}, TOP_PREV = {TOP_PREV}, TOP_NEXT = {TOP_NEXT}, "
        f"TOP_CLOSE = {TOP_CLOSE};",
        f"static const uint8_t NOTIFY_OK = {n_ok};",
        f"static const uint8_t NOTIFY_ACTION = {n_action};",
        f"static const uint8_t HOME_WEATHER = {h_weather};",
        f"static const uint8_t HOME_BUTTON_LEFT = {h_left}, HOME_BUTTON_RIGHT = {h_right};",
        f"static const uint8_t CLOCK_TOUCH = {k_touch};",
        f"static const uint8_t DETAILS_BACK = {d_back};",
        f"static const uint8_t GRAPH_WAVE = {wave};",
        f"static const uint8_t GRAPH_BACK = {gr_back};",
        f"static const uint8_t HOME_CLOCK = {h_clock};",
        *[f"static const uint8_t {name} = {cid};" for name, cid in touch],
        "",
        "// Tile (1-based) of the grid page for a touched component ID, 0 if it is none.",
        "inline uint8_t tile_for(uint8_t component_id) {",
    ]
    for n, cid in enumerate(tile_ids, 1):
        defs.append(f"  if (component_id == {cid}) return {n};")
    defs += ["  return 0;", "}", "", "inline uint8_t entity_row_for(uint8_t component_id) {"]
    for n, cid in enumerate(row_ids, 1):
        defs.append(f"  if (component_id == {cid}) return {n};")
    defs += ["  return 0;", "}", "", "inline uint8_t home_tile_for(uint8_t component_id) {"]
    for n, cid in enumerate(value_ids, 1):
        defs.append(f"  if (component_id == {cid}) return {n};")
    defs += ["  return 0;", "}", "", "inline uint8_t detail_button_for(uint8_t component_id) {"]
    for n, (a, b) in enumerate(det_ids, 1):
        defs.append(f"  if (component_id == {a} || component_id == {b}) return {n};")
    defs += ["  return 0;", "}", ""]
    defs += weather_table(weather_places)
    defs += theme_table(pages)
    defs += wall_table(pages)
    defs += ["}  // namespace nspanel_custom", ""]

    return pages, defs


def _box(comp: dict[str, object]) -> tuple[int, int, int, int]:
    return int(comp["x"]), int(comp["y"]), int(comp["w"]), int(comp["h"])  # type: ignore[call-overload]


def check_overrides(pages: list[Page]) -> None:
    """Every override names a component, and a moved touch area does not overlap another touch area."""
    unknown = set(OVERRIDDEN) - APPLIED
    assert not unknown, f"overrides.json names components that do not exist: {sorted(unknown)}"
    for page in pages:
        touch = [c for c in page.components
                 if (c.get("sendkey") == 3 or c["type"] == "hotspot") and "x" in c
                 and c["name"] not in ("m_bg", "m_close")]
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


def weather_table(places: list[dict[str, object]]) -> list[str]:
    """C++: where the weather icons stand (now, then the days), and their layers."""
    font = RESOURCES["fonts"].index
    colors = list(weather_icons.COLORS)
    layers = [(icon, glyph, colors.index(color)) for icon, parts in weather_icons.layers().items()
              for glyph, color, _ in parts]
    return [
        "struct WeatherPlace {",
        "  const char *name;",
        "  uint16_t x, y, w, h;",
        "  uint8_t font;",
        "};",
        "static const WeatherPlace WEATHER_PLACES[] = {",
        *[f'    {{"{c["name"]}", {c["x"]}, {c["y"]}, {c["w"]}, {c["h"]}, {font(c["font"])}}},' for c in places],
        "};",
        "// Colours of the layers, on a dark and on a light background: " + ", ".join(colors) + ".",
        "static const uint16_t WEATHER_COLORS[][2] = {"
        + ", ".join(f"{{{rgb565(dark)}, {rgb565(light)}}}" for dark, light in weather_icons.COLORS.values()) + "};",
        "// The icon of a condition, and one layer of it in the Weather fonts; from the back to the front.",
        "struct WeatherLayer {",
        "  const char *icon, *glyph;",
        "  uint8_t color;",
        "};",
        "static const WeatherLayer WEATHER_LAYERS[] = {",
        *[f"    {{{cpp_string(icon)}, {cpp_string(glyph)}, {color}}}," for icon, glyph, color in layers],
        "};",
        "",
    ]


def layout_json(pages: list[Page]) -> str:
    """The layout for the HMI editor: pages and components with what it may change and what it must keep."""
    return json.dumps(
        {
            "version": 1,
            "tiles": {
                "home": [[*at, HOME_TILE_W, HOME_TILE_H] for at in HOME_TILE_AT],
                "qr": [*QR_AT, HOME_TILE_W, HOME_TILE_H],
                "grid": [[*at, TILE_W, TILE_H] for at in TILE_AT],
            },
            "screen": {"w": SCREEN_W, "h": SCREEN_H, "usable_w": USABLE_W},
            "backgrounds": BACKGROUNDS,
            # For a preview: the shapes in a box of 24 x 24, the colours on a dark and on a light background, and for
            # each icon its parts from the back to the front: colour, shape, x, y, size
            "weather": {"shapes": weather_icons.SHAPES, "colors": weather_icons.COLORS, "icons": weather_icons.ICONS},
            "fonts": list(FONTS),
            "editable": list(EDITABLE),
            "pages": [
                {
                    "name": page.name,
                    "background": page.has_wallpaper,
                    "components": [
                        {
                            "name": c["name"],
                            "type": c["type"],
                            "x": c.get("x"),
                            "y": c.get("y"),
                            "w": c.get("w"),
                            "h": c.get("h"),
                            "font": c.get("font"),
                            "touch": c.get("sendkey") == 3 or c["type"] == "hotspot",
                            "bco": c.get("bco"),
                            "bg": ROLE_NAMES_BG.get(str(c.get("bco"))),
                            "fg": ROLE_NAMES_FG.get(str(c.get("pco"))),
                            "txt": c.get("txt", ""),
                        }
                        for c in page.components
                        if "x" in c and c["type"] != "picture"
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
        (PAGES_DIR / f"{page.name}.nx").write_text(page.nx(), encoding="utf-8")
    HEADER.write_text("\n".join(header), encoding="utf-8")
    LAYOUT.parent.mkdir(parents=True, exist_ok=True)
    LAYOUT.write_text(layout_json(pages), encoding="utf-8")
    print(f"Wrote {len(pages)} pages and {HEADER.relative_to(ROOT)}")


if __name__ == "__main__":
    main()

"""Draws the screens with the firmware's own code (panel.cpp) on the simulated display, and tests the touches.

Needs a C++ compiler and nxwright:  nxwright test tests
The pictures are written to the folder in SCREENS_OUT, if it is set.
"""

import os
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

from nxwright.testing import AppSimulation

ROOT = Path(__file__).resolve().parent.parent
APP = ROOT / "hmi/src/nspanel_custom"
HEADERS = (
    "esphome/components/api/api_server.h",
    "esphome/components/nextion/nextion.h", "esphome/components/uart/uart_component.h",
    "freertos/FreeRTOS.h", "freertos/task.h", "esphome/core/application.h", "esphome/core/hal.h",
    "esphome/core/helpers.h", "esphome/core/defines.h", "esphome/core/version.h", "esphome/core/log.h",
    "esphome/core/preferences.h", "esphome/components/time/posix_tz.h", "esp_wifi.h", "nvs.h", "esphome/core/time.h", "esp_heap_caps.h", "esp_chip_info.h", "esp_http_client.h",
    "esp_system.h", "esp_timer.h",
)


def panel_output() -> dict[str, list[str]]:
    with tempfile.TemporaryDirectory() as tmp:
        for header in HEADERS:
            path = Path(tmp) / header
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('#include "mock.h"\n')
        program = Path(tmp) / "panel"
        subprocess.run(["g++", "-std=gnu++20", "-Wall", "-Wno-unused", "-I", tmp, "-I", ROOT / "tests", "-I",
                        ROOT / "esphome", ROOT / "tests/panel.cpp", "-o", program], check=True)
        out = subprocess.run([program], check=True, capture_output=True, text=True).stdout
    pictures: dict[str, list[str]] = {}
    for line in out.splitlines():
        if line.startswith("# "):
            pictures[line[2:]] = commands = []
        else:
            commands.append(line)
    return pictures


def app_page(name: str) -> int:
    """The page's number in touch messages."""
    ids = (ROOT / "esphome/nspanel_custom_ids.h").read_text()
    return int(re.search(rf"PAGE_{name.upper()} = (\d+);", ids)[1])


class ScreensTest(unittest.TestCase):
    def test_screens(self):
        app = AppSimulation(str(APP))
        pngs = {}
        for name, commands in panel_output().items():
            for command in commands:
                # The real display paints the page again after this, over the tiles and dots
                self.assertNotRegex(command, r"^(home|grid|thermostat|media)\.bco=", name)
                app.send(command)
            pngs[name] = app.screen()["png"]
            # The real display paints a changed component later than the commands behind it: nothing may be lost then
            for component in dict.fromkeys(re.findall(r"^(\w+)\.\w+=", "\n".join(commands), re.M)):
                if f"vis {component},0" not in commands:
                    app.send(f"ref {component}")
            with self.subTest(name, late=True):
                self.assertTrue(app.screen()["png"] == pngs[name], "a changed component covers a shape")
            if out := os.environ.get("SCREENS_OUT"):
                (Path(out) / f"{name}.png").write_bytes(pngs[name])
        # A change drawn over a page looks the same as the page drawn anew
        for name in pngs:
            if f"{name}_fresh" in pngs:
                with self.subTest(name):
                    self.assertTrue(pngs[name] == pngs[f"{name}_fresh"], "the two pictures differ")


class TouchTest(unittest.TestCase):
    def touch(self, page: str, start: tuple[int, int], end: tuple[int, int]) -> list[tuple[int, int, int]]:
        """The touch messages (page, component, pressed) of one touch."""
        app = AppSimulation(str(APP), page=page)
        app.line.timeout = 0.2
        app.line.read(1000)
        app.press_at(*start)
        app.move(*end)
        app.wait(0.06)  # the real display does not know where the finger was lifted: a timer follows it
        app.release()
        messages = app.line.read(1000).split(b"\xff\xff\xff")
        return [(m[1], m[2], m[3]) for m in messages if m[:1] == b"\x65" and len(m) == 4]

    def test_tap_and_swipe(self):
        press, release = self.touch("grid", (60, 80), (70, 80))
        self.assertEqual((press[1], press[2]), (release[1], 1))
        self.assertEqual(release[2], 0)
        self.assertEqual(self.touch("grid", (300, 80), (200, 90))[-1], (1, 250, 0))
        self.assertEqual(self.touch("home", (200, 200), (300, 190))[-1], (0, 251, 0))
        ids = (ROOT / "esphome/nspanel_custom_ids.h").read_text()
        left, right = map(int, re.search(r"HOME_BUTTON_LEFT = (\d+), HOME_BUTTON_RIGHT = (\d+)", ids).groups())
        for at, button in (((300, 182), left), ((360, 236), left), ((370, 182), right), ((430, 236), right)):
            self.assertEqual(self.touch("home", at, at)[-1], (0, button, 0))

    def test_other_movements(self):
        for start, end in (((240, 10), (240, 60)), ((60, 80), (90, 130))):  # a little down from the dots, and slantwise
            self.assertEqual(self.touch("grid", start, end)[-1], (1, 0, 0), "neither a tap nor a swipe")
        # One message for one swipe, however long the finger stays, and also for a swipe from the frame
        self.assertEqual([m[1] for m in self.touch("home", (470, 200), (40, 200)) if not m[2]], [250])

    def test_down_and_up(self):
        for start, end, swipe in (((240, 5), (240, 200), 252), ((60, 80), (100, 180), 252), ((90, 300), (90, 100), 253)):
            for page in ("home", "grid", "thermostat", "media", "settings"):
                self.assertEqual([m[1] for m in self.touch(page, start, end) if not m[2]], [swipe], page)

    def test_slanting(self):
        for start, end in (((120, 250), (180, 165)), ((300, 60), (240, 140))):  # neither to the side nor up or down
            self.assertEqual(self.touch("home", start, end)[-1][1:], (0, 0))

    def test_settings(self):
        self.assertEqual(self.touch("settings", (40, 80), (40, 80))[-1], (21, 180, 0))
        self.assertEqual(self.touch("settings", (420, 290), (420, 290))[-1], (21, 195, 0))

    def test_swipe_starts_anywhere(self):
        # Not on what can be tapped on these pages: the volume bar and the buttons
        taps = {"media": lambda x, y: 243 <= x < 411 and 250 <= y < 300, "timer": lambda x, y: y >= 226,
                "stopwatch": lambda x, y: y >= 226,
                "wakeups": lambda x, y: y >= 38 and (x >= 350 or y >= 246),
                "alarm_code": lambda x, y: 246 <= x < 444 and 48 <= y < 304, "details": lambda x, y: y >= 140, "graph": lambda x, y: y >= 274}
        for page in ("home", "grid", "thermostat", "media", "entities", "weather", "utilities", "qrcode", "timer",
                     "stopwatch", "wakeups", "alarm", "alarm_code", "details", "graph"):
            app = AppSimulation(str(APP), page=page)
            app.line.timeout = 0.02
            app.line.read(1000)
            for x in range(6, 450, 37):
                for y in range(6, 320, 13):
                    if page in taps and taps[page](x, y):
                        continue
                    app.press_at(x, y)
                    app.move(x + 100 if x < 225 else x - 100, y)
                    app.wait(0.06)
                    app.release()
                    swipe = 251 if x < 225 else 250
                    self.assertIn(bytes((0x65, app_page(page), swipe, 0)), app.line.read(1000), f"{page} {x},{y}")

    def test_cross(self):
        for page in ("grid", "thermostat", "media"):
            for at in ((430, 12), (470, 5), (385, 44)):  # also beside the cross
                self.assertEqual(self.touch(page, at, at)[-1], (app_page(page), 245, 0))

    def test_wheels(self):
        steps = lambda *touch: [m[1] for m in self.touch("timer", *touch) if 212 <= m[1] < 218 and not m[2]]
        self.assertEqual(steps((70, 190), (70, 130)), [212] * 5)  # hours, finger up: more
        self.assertEqual(steps((220, 110), (222, 170)), [215] * 5)  # minutes, finger down: less
        self.assertEqual(steps((360, 60), (360, 60)), [217])  # a tap on the second above
        self.assertEqual(steps((360, 190), (360, 190)), [216])
        self.assertEqual([m[1] for m in self.touch("timer", (70, 190), (170, 185)) if not m[2]], [251])  # sideways
        self.assertEqual(steps((450, 190), (450, 100)), [])  # beside the wheels
        clock = [m[1] for m in self.touch("wakeup", (70, 160), (70, 100)) if not m[2]]
        self.assertEqual(clock[:5], [212] * 5)

    def test_dim(self):
        def slide(page, *points):
            app = AppSimulation(str(APP), page=page)
            app.send("dt1=200")  # the first tile dims
            app.line.timeout = 0.2
            app.line.read(1000)
            app.press_at(*points[0])
            for point in points[1:]:
                app.move(*point)
                app.wait(0.06)
            app.release()
            return [m[2] for m in app.line.read(2000).split(b"\xff\xff\xff") if len(m) == 4 and not m[3]]
        self.assertEqual(slide("grid", (60, 150), (60, 125), (60, 85)), [200] * 10 + [0])  # 40 pixels: 10 steps up
        self.assertEqual(slide("grid", (60, 60), (60, 85), (160, 93)), [201] * 2 + [0])  # drifts to the side
        self.assertEqual(slide("grid", (60, 150), (90, 145)), [251])
        self.assertEqual(slide("grid", (210, 150), (210, 60)), [253])  # a tile that does not dim
        self.assertEqual(slide("timer", (70, 190), (70, 154), (170, 154)), [212] * 3 + [0])

    def test_detail_slider(self):
        self.assertEqual(self.touch("details", (124, 252), (124, 252))[-1], (7, 220, 0))
        self.assertEqual(self.touch("details", (124, 252), (244, 252))[-1], (7, 230, 0))  # slides to 50%, no swipe
        self.assertEqual(self.touch("details", (300, 252), (470, 252))[-1], (7, 240, 0))
        app = AppSimulation(str(APP), page="details")
        app.send("vis m_dslide,0")  # without a slider: a swipe, as elsewhere
        app.line.timeout = 0.2
        app.line.read(1000)
        app.press_at(150, 252)
        app.move(280, 252)
        app.wait(0.06)
        app.release()
        self.assertIn(bytes((0x65, 7, 251, 0)), app.line.read(1000))

    def test_window(self):
        def slide(side, *points):
            app = AppSimulation(str(APP), page="cover")
            app.send(f"cside={side}")
            app.line.timeout = 0.2
            app.line.read(1000)
            app.press_at(*points[0])
            for point in points[1:]:
                app.move(*point)
                app.wait(0.06)
            app.release()
            return [(m[2] - 200, m[3]) for m in app.line.read(2000).split(b"\xff\xff\xff") if len(m) == 4]
        # A screen follows the finger down, in 20 steps; the same place is reported once
        self.assertEqual(slide(0, (100, 48), (100, 168), (150, 169), (100, 295)), [(0, 1), (10, 1), (20, 1), (20, 0)])
        self.assertEqual(slide(0, (100, 40)), [(0, 1), (0, 0)])
        # Curtains: from both sides to the middle, and no swipe to the side
        self.assertEqual(slide(1, (20, 100), (72, 100), (122, 100)), [(0, 1), (10, 1), (20, 1), (20, 0)])
        self.assertEqual(slide(1, (224, 100), (172, 200)), [(0, 1), (10, 1), (10, 0)])
        self.assertEqual(self.touch("cover", (340, 130), (340, 130))[-1], (22, 16, 0))
        self.assertEqual(self.touch("cover", (400, 200), (300, 200))[-1], (22, 250, 0))

    def test_alarm_keys(self):
        ids = (ROOT / "esphome/nspanel_custom_ids.h").read_text()
        for name, at in (("KEY_1", (260, 60)), ("KEY_0", (345, 290)), ("KEY_OK", (440, 290)), ("CODE_BACK", (120, 280))):
            cid = int(re.search(rf"ALARM_{name} = (\d+)", ids)[1])
            self.assertEqual(self.touch("alarm_code", at, at)[-1], (23, cid, 0))
        key = int(re.search(r"ALARM_KEY_5 = (\d+)", ids)[1])
        self.assertEqual(self.touch("alarm_code", (345, 140), (290, 145))[-1], (23, key, 0))  # a sliding finger still types
        for x, zone in ((14, 200), (130, 203), (440, 211)):  # the bar with the modes
            self.assertEqual(self.touch("alarm", (x, 240), (x, 240))[-1], (12, zone, 0))

    def test_screensaver(self):
        for end in ((240, 160), (100, 300)):  # any touch, also one that slides
            self.assertEqual(self.touch("clock", (240, 160), end), [(6, 1, 1), (6, 1, 0)])

    def test_zones(self):
        self.assertEqual(self.touch("media", (247, 275), (247, 275))[-1], (16, 220, 0))
        self.assertEqual(self.touch("media", (247, 275), (350, 275))[-1], (16, 233, 0))  # slides, no swipe
        self.assertEqual(self.touch("media", (247, 275), (100, 275))[-1], (16, 220, 0))
        self.assertEqual(self.touch("thermostat", (430, 160), (430, 160))[-1], (14, 211, 0))


if __name__ == "__main__":
    unittest.main()

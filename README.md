# NSPanel custom firmware

Own ESPHome firmware and Nextion display for the **Sonoff NSPanel (EU)**, set up from Home Assistant by
[nspanel-easy-integration](https://github.com/wizzard722/nspanel-easy-integration).

The panel only draws. What it shows and what a tap does comes from the integration, through a small API:
see [docs/api.md](docs/api.md). What is done and what follows: [docs/plan.md](docs/plan.md). How it is built and why: [docs/architecture.md](docs/architecture.md) and [docs/adr/](docs/adr/README.md).

> Status: [v1.0.1](https://github.com/wizzard722/nspanel-custom-firmware/releases/tag/v1.0.1): all
> phases built, only partly tested on a real panel ([test list](docs/panel-test.md)).

## What is where

| Path | What |
| --- | --- |
| `esphome/nspanel_custom.yaml` | The firmware, as an ESPHome package |
| `esphome/nspanel_custom.h` | Slot memory and drawing |
| `esphome/nspanel_custom_ids.h` | Component IDs of the display, generated |
| `esphome/addon_encryption.yaml` | Encrypted connection (on in the example, remove to switch off) |
| `esphome/addon_bluetooth_proxy.yaml` | Optional Bluetooth proxy |
| `hmi/src/nspanel_custom/` | The display, as text in the [nxwright](https://github.com/nixiewright/nxwright) format |
| `hmi/nspanel_custom.tft` | The built display file, made by CI on every push to `main` |
| `tools/gen_pages.py` | Generates the display pages and the ID header from one layout |
| `layout/layout.json` | Every page and component, for the HMI editor; generated |
| `layout/overrides.json` | Position, size and font changes from the HMI editor, applied by the generator |
| `.github/workflows/` | `build.yml` compiles the firmware and builds the TFT; `release.yml` tags a release |
| `examples/nspanel-woonkamer.yaml` | Example device configuration, Wi-Fi from `secrets.yaml` |
| `examples/nspanel-setup-on-panel.yaml` | Example without Wi-Fi settings: the panel asks for them |

## Screen

- **boot**: start-up steps, device facts and an ESPHome-style log.
- **home**: room, status chips, clock, date, weather, a status line, the indoor temperature and values on 5 tiles. Swipe for the
  other pages.
- **buttons** (7, and 4 pages of 8), **media**, **entities** (4 x 8 values), **utilities**, **timer**, **alarm** and
  **QR code**: one ring of pages, previous/next.
- **thermostat** or climate entity: swipe down. **Settings** of the panel: swipe up.
- **weather** (5 days), **graph** (24 hours of a home value), **details** (controls of one entity),
  **countdown** (alarm exit delay), **clock** (screensaver), **diagnostics** (hold the clock on home).
- **notify**: messages queued by priority, with an optional action button (e.g. a doorbell).

480x320, landscape. The right 30 px of the EU panel sit behind the bezel, so nothing is drawn there.

## Mockups

Design mockups of the screens on the real panel (black or white housing, two flat push buttons). The firmware
follows them as far as the Nextion display allows; colours, fonts and icons on the panel can differ a little.

**Boot screen** (the chosen *classic* one is built, ADR 0025)

|   |   |   |
| --- | --- | --- |
| <img src="docs/mockups/11-boot-classic.png" width="280" alt="Boot, classic (built)"><br>Boot, classic (built) | <img src="docs/mockups/white-11-boot-classic.png" width="280" alt="Boot, classic, white panel"><br>Boot, classic, white panel | <img src="docs/mockups/12-boot-modern.png" width="280" alt="Boot, modern"><br>Boot, modern |

**Flat dark**

|   |   |   |
| --- | --- | --- |
| <img src="docs/mockups/01-home-clock-weather.png" width="280" alt="Home: clock and weather"><br>Home: clock and weather | <img src="docs/mockups/02-lights.png" width="280" alt="Lights"><br>Lights | <img src="docs/mockups/03-climate.png" width="280" alt="Climate"><br>Climate |
| <img src="docs/mockups/04-scenes.png" width="280" alt="Scenes"><br>Scenes | <img src="docs/mockups/05-media.png" width="280" alt="Media"><br>Media | <img src="docs/mockups/white-01-home.png" width="280" alt="Home, white panel"><br>Home, white panel |
| <img src="docs/mockups/white-02-lights.png" width="280" alt="Lights, white panel"><br>Lights, white panel |   |   |

**Modern**

|   |   |   |
| --- | --- | --- |
| <img src="docs/mockups/06-modern-home-light.png" width="280" alt="Home, light"><br>Home, light | <img src="docs/mockups/07-modern-bento.png" width="280" alt="Overview (bento)"><br>Overview (bento) | <img src="docs/mockups/08-modern-thermostat.png" width="280" alt="Thermostat"><br>Thermostat |
| <img src="docs/mockups/09-modern-scenes.png" width="280" alt="Colour scenes"><br>Colour scenes | <img src="docs/mockups/10-modern-alarm.png" width="280" alt="Alarm keypad"><br>Alarm keypad | <img src="docs/mockups/white-06-modern-home.png" width="280" alt="Home, light, white panel"><br>Home, light, white panel |

**Light themes for the white panel** (`linen`, `frost`, `sage`, integration ADR 0025)

|   |   |   |
| --- | --- | --- |
| <img src="docs/mockups/theme-linen-home.png" width="280" alt="Linen: home"><br>Linen: home | <img src="docs/mockups/theme-frost-home.png" width="280" alt="Frost: home"><br>Frost: home | <img src="docs/mockups/theme-sage-home.png" width="280" alt="Sage: home"><br>Sage: home |
| <img src="docs/mockups/theme-linen-lights.png" width="280" alt="Linen: lights"><br>Linen: lights | <img src="docs/mockups/theme-frost-lights.png" width="280" alt="Frost: lights"><br>Frost: lights | <img src="docs/mockups/theme-sage-lights.png" width="280" alt="Sage: lights"><br>Sage: lights |

## Features

- **Set up from Home Assistant**: buttons, values, chips, pages, theme (dark, or light themes for the white panel),
  language (English, Dutch) and timings come from the integration; changes apply live, without a restart.
- **Messages**: a queue by priority with a timeout, a sound, an optional action button and a confirm; the doorbell
  shows on top. Home Assistant hears how each message was closed.
- **Screen**: brightness by day and by night, a clock screensaver, wake on motion, cleaning mode (touch off for a
  while) and a child lock (hold the left button 5 s to unlock).
- **Kitchen timer** with buzzer, **thermostat** on a chosen relay with a temperature offset, **alarm keypad** with
  arm modes and an arming countdown that can be dismissed.
- **Energy and waste**: utilities page with flows, and a 24-hour graph behind every home value.
- **Diagnostics** on the panel: hold the clock on the home page.
- **Hardware buttons**: short and long press go to Home Assistant; each button can also switch its relay directly. Hold one to
  open its light, then dim it with both.
- **Robust start**: boot screen with every step, Wi-Fi from `secrets.yaml` or set up on the panel, offline banner,
  only changes are sent to the display, and as few restarts as possible.
- **Light on the ESP32**: the panel draws and remembers; all logic lives in Home Assistant.

## Installing

Step by step: [docs/install.md](docs/install.md). From NSPanel Easy and back: [docs/migration.md](docs/migration.md).
Changes per version: [CHANGELOG.md](CHANGELOG.md). In short:

1. Back up the Sonoff firmware: `esptool.py read_flash 0x0 0x400000 nspanel-backup.bin`.
2. Copy `examples/nspanel-woonkamer.yaml` to your ESPHome folder, change the names, and flash it once over USB
   (3.3 V serial adapter, GPIO0 to GND at power-on). After that, updates go over the air.
3. In Home Assistant press **Upload TFT** on the panel's device page. If the first upload from the Sonoff screen
   fails, first upload NSPanel Easy's small `nspanel_blank.tft` (set its URL in `tft_url`), then this one.
4. Encryption is on in the example (`addon_encryption.yaml`); remove that line to switch it off. Uncomment the
   Bluetooth proxy line to switch that on.

## Wi-Fi

The Wi-Fi network comes from `secrets.yaml` (`wifi_ssid`, `wifi_password`). Without it, or when the network
cannot be reached for 2 minutes, the panel opens the hotspot `<name>-setup` and shows on its screen how to
connect: join it and open http://192.168.4.1. The panel saves the network you choose.

## Releases

A release is a tag `v<version>` with the display file attached; see [CHANGELOG.md](CHANGELOG.md) and
[ADR 0037](docs/adr/0037-releases-and-versions.md). Set `firmware_ref` in your device configuration to a tag to stay
on a release, or `main` to follow the newest build. The integration serves the display file of its pinned release
from Home Assistant, so updating the display (per panel or for all) works over the local network.

The device page in Home Assistant shows **Firmware version** and **TFT version**; they should be the same.
When they differ, the panel uploads the TFT that belongs to its firmware by itself, about a minute after it has started
(switch **Automatic TFT update**, [ADR 0039](docs/adr/0039-automatic-tft-update.md)).

To make a release: update the project `version` in `esphome/nspanel_custom.yaml`, run `python3 tools/gen_pages.py`
(it puts the version in the TFT), update `CHANGELOG.md`, wait for green CI on `main` (the release needs it, so no `[skip ci]` in the last commit), then run the *Release* workflow from the Actions tab.

## Changing the display

Moving or resizing components, or changing their font, needs no code: put the change in
`layout/overrides.json` (the HMI editor on the NSPanels page writes it; see
[ADR 0038](docs/adr/0038-layout-as-data-for-the-hmi-editor.md)), then run the generator. For new components or pages,
edit the layout in `tools/gen_pages.py` (not the `.page.toml` files), then run `python3 tools/gen_pages.py`.
That rewrites the pages and `esphome/nspanel_custom_ids.h`, so the firmware and the display keep the same IDs.
CI checks that both are up to date and builds the TFT. To build it yourself:

```
pip install "git+https://github.com/nixiewright/nxwright@a392a62fc16d63975990988f9d68930ed75a1ecb"
nxwright compile hmi/src/nspanel_custom hmi/nspanel_custom.tft --download
```

`--download` fetches the Nextion Editor 1.68.2 firmware (about 50 MB) once; nxwright does not ship it.

## License

MIT. Third-party material: [NOTICE.md](NOTICE.md).

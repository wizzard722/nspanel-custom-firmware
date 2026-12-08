# NSPanel custom firmware

Own ESPHome firmware and Nextion display for the **Sonoff NSPanel (EU)**, set up from Home Assistant by
[nspanel-easy-integration](https://github.com/wizzard722/nspanel-easy-integration).

The panel only draws. What it shows and what a tap does comes from the integration, through a small API:
see [docs/api.md](docs/api.md). What is done and what follows: [docs/plan.md](docs/plan.md). How it is built and why: [docs/architecture.md](docs/architecture.md) and [docs/adr/](docs/adr/README.md).

> Status: 0.9.0, all phases built; not yet tested on a real panel ([test list](docs/panel-test.md)).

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
| `examples/nspanel-woonkamer.yaml` | Example device configuration, Wi-Fi from `secrets.yaml` |
| `examples/nspanel-setup-on-panel.yaml` | Example without Wi-Fi settings: the panel asks for them |

## Screen

- **boot**: start-up steps, device facts and an ESPHome-style log.
- **home**: room, status chips, clock, date, weather, temperatures, a status line, 4 values, 7 buttons and the page ring.
- **grid** (4 x 8 buttons), **entities** (4 x 8 values), **utilities**, **timer**, **thermostat**, **alarm** and
  **QR code**: one ring of pages, previous/next.
- **weather** (5 days), **graph** (24 hours of a home value), **details** (controls of one entity),
  **countdown** (alarm exit delay), **clock** (screensaver), **diagnostics** (hold the clock on home).
- **notify**: messages queued by priority, with an optional action button (e.g. a doorbell).

480x320, landscape. The right 30 px of the EU panel sit behind the bezel, so nothing is drawn there.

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

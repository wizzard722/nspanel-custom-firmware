# Roadmap

What the firmware does now, and what follows. Most features have a firmware part (this repository) and an
integration part ([nspanel-easy-integration](https://github.com/wizzard722/nspanel-easy-integration)).

## In 0.1 (firmware)

| Feature | How |
| --- | --- |
| Home page with clock, date (nl/en), weather icon, outdoor and indoor temperature, status line | `settings`, `home_text` |
| 4 slots on home, 4 grid pages of 6 slots, filled by the integration | `slot`, `slot_state`, `grid_page`, `grid_pages` |
| Short and long taps on slots | `tap` event |
| Messages that close after a set time, with priority (`info`, `warning`, `alarm`), own colour and sound, and an OK that reports back | `notify` with `timeout_s`, `level`, `notify_id`; `notify_closed` event |
| Back to home after a set time without a touch | `settings.home_after_s` |
| Hardware buttons configurable: relay or not, and short and long press to Home Assistant | `settings.relayN_local`, `hw_button` event |
| OTA of firmware and TFT, per panel or for all | ESPHome dashboard for the firmware, `upload_tft` action for the display |
| All of the NSPanel's memory: 4 MB flash, 4 MB PSRAM on its own pins, Wi-Fi and network buffers in PSRAM | `esp32` and `psram` in `nspanel_custom.yaml`; heap and PSRAM sensors |
| Bluetooth proxy, as an option | `addon_bluetooth_proxy.yaml` |

## Next

| Feature | Firmware | Integration |
| --- | --- | --- |
| **Driver in the integration** | - | Second firmware type next to NSPanel Easy: listen to `esphome.nspanel_custom`, turn a profile into `slot`/`settings` calls. Needs an ADR that amends ADR 0002. |
| **Night clock / idle screen** | New `screensaver` page with a large clock, dimmed; `settings.night_brightness`, `night_from`, `night_to` | Night times per profile |
| **Brightness by time of day** | `brightness` already settable | Send `settings` with a new brightness on a schedule, or follow a lux sensor |
| **Wake on motion** | Done: `wake` action | Call `wake` when a motion sensor in the room turns on |
| **Doorbell popup** | New `doorbell` page: title, icon, buttons (open, talk, ignore), closes after a time | Fire on the doorbell entity. A camera snapshot is hard: the Nextion cannot decode JPEG, so the ESP would have to draw it pixel by pixel (slow, about 10-20 s). First version without the picture. |
| **Room-aware panels** | - | Profile templates per area (ADR 0020) fill the slots with the room's lights and climate |
| **Energy and waste** | Slots and `home_text` are enough; later a dedicated page with bars | Current use, electricity price and tomorrow's container as slots or as the status line |
| **Alarm with PIN** | New `keypad` page; the PIN goes to Home Assistant, never checked on the panel | Arm and disarm `alarm_control_panel` with the code |
| **OTA for many panels** | - | One button "update all", or per panel; firmware first, then the TFT, one panel at a time |
| **Climate page** | New `climate` page with setpoint up and down | Bind a climate entity |
| **Light page** | New `light` page with brightness and colour temperature sliders | Long tap on a light slot opens it |

## Open questions

- The grid has 4 pages of 6 slots. More pages cost only RAM (in PSRAM), so this can grow if needed.
- Doorbell camera picture: worth the slow drawing, or text and icon only?

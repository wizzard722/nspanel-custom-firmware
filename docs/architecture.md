# Architecture

The NSPanel custom firmware draws what the
[nspanel-easy-integration](https://github.com/wizzard722/nspanel-easy-integration) tells it to draw.

## Overview

```
 NSPanel (this firmware)                                  Home Assistant
 ┌──────────────────────────────┐   event esphome.nspanel_custom    ┌──────────────────────────────┐
 │ ESPHome: nextion, relays,     │ ─────────────────────────────▶  │ nspanel-easy-integration      │
 │ buttons, NTC, buzzer, BLE     │   (boot, config_request, tap,   │  driver for this firmware      │
 │ nspanel_custom.h: slot state, │    hw_button, page, notify_...) │  profiles, themes, NSPanels    │
 │ drawing, themes               │                                  │  page, OTA                     │
 │                               │ ◀─────────────────────────────  │                                │
 │ Nextion display (TFT)         │   actions esphome.<node>_slot,  │ RoomControl (messages via      │
 │  home, grid, notify           │   settings, theme, notify, ...  │  notification_show)            │
 └──────────────────────────────┘                                  └──────────────────────────────┘
```

| Part | Where | Role |
| --- | --- | --- |
| ESPHome package | `esphome/nspanel_custom.yaml` | Hardware, API actions, events, touch handling |
| State and drawing | `esphome/nspanel_custom.h` | Slots, settings, theme; draws a page from state |
| Generated IDs | `esphome/nspanel_custom_ids.h` | Component IDs, slot lookups, theme table |
| Display source | `hmi/src/nspanel_custom/` | Pages in nxwright format, fonts |
| Layout | `tools/gen_pages.py` | The one source of the pages and the IDs |
| Add-ons | `esphome/addon_*.yaml` | Optional packages (encryption, Bluetooth proxy) |
| Contract | `docs/api.md` | Events and actions, API version |

## Principles

1. **The panel draws, the integration decides.** The firmware holds no Home Assistant entity IDs and no
   behaviour per entity. It shows slots and reports taps. ([ADR 0005](adr/0005-panel-only-draws.md))
2. **The contract is written down and versioned.** Every event and action is in `docs/api.md` before it is used;
   `api_version` changes only for a breaking change. ([ADR 0006](adr/0006-own-api.md))
3. **The panel asks, the integration answers.** After a start the panel asks for its configuration until it has it.
   ([ADR 0007](adr/0007-panel-asks-for-config.md))
4. **Everything is configurable, with a sane default.** No display choice is a constant on the panel.
   ([ADR 0011](adr/0011-everything-configurable.md))
5. **One source for the layout.** Pages and component IDs come from `tools/gen_pages.py`; generated files are never
   edited by hand. ([ADR 0004](adr/0004-one-layout-source.md))
6. **Stay close to ESPHome.** Use ESPHome's own components; our C++ stays small and in one header.
   ([ADR 0002](adr/0002-esphome-nextion-component.md))
7. **Everything is text and is built by CI.** The display is source in git; CI compiles the firmware and the TFT.
   ([ADR 0003](adr/0003-display-source-as-text.md), [ADR 0017](adr/0017-ci-builds.md))
8. **Look is data, not firmware.** Themes and formats are sent at runtime; changing them needs no upload.
   ([ADR 0010](adr/0010-themes.md))
9. **Use the hardware fully, fail loudly.** All flash and PSRAM are used; missing PSRAM stops the boot.
   ([ADR 0012](adr/0012-use-all-memory.md))
10. **Options are packages.** A feature that costs memory or radio time is an add-on package, off by default.
    ([ADR 0013](adr/0013-bluetooth-proxy-optional.md))
11. **Updates never take the house down.** Panels update one at a time; the TFT upload is fast and retried,
    and automatic uploads are limited per firmware version. ([ADR 0014](adr/0014-tft-upload.md),
    [ADR 0015](adr/0015-ota-per-panel-or-all.md), [ADR 0039](adr/0039-automatic-tft-update.md))
12. **Be a good neighbour.** Keep the actions other tools already use (NSPanel Easy's notifications), credit what
    we reuse. ([ADR 0009](adr/0009-easy-compatible-notifications.md), [ADR 0018](adr/0018-mit-license.md))
13. **Secure by default, switchable.** The connection to Home Assistant is encrypted unless the user takes the
    add-on out. ([ADR 0020](adr/0020-encryption-optional.md))
14. **Spare the ESP32.** Build for the exact chip, send the display only what changed, and let timers on the
    panel do the counting. ([ADR 0022](adr/0022-built-for-the-esp32-d0wd-v3.md))
15. **Always start, always come back.** The panel never depends on Home Assistant to boot or to switch its relays,
    recovers its display by itself, and can always be updated over the air.
    ([ADR 0023](adr/0023-robust-boot-and-connection.md))
16. **Live, not restart.** Every change is applied while the panel runs; the ESP32 restarts only for a firmware
    update or as a last-resort recovery. ([ADR 0024](adr/0024-live-configuration.md))
17. **Show what it is doing.** From power-on the panel shows who it is and each start-up step, so a problem is
    visible on the wall without a laptop. ([ADR 0025](adr/0025-boot-screen.md))
18. **Works without Home Assistant where it can.** Local things (relays, their bars, clock, timer, pages) keep
    working while Home Assistant is away, also after a restart; what needs it is grey and a tap says so.
    ([ADR 0026](adr/0026-home-screen-layout.md), [ADR 0047](adr/0047-keep-working-without-home-assistant.md))
19. **One display page per kind of page.** Pages of the same kind (grid 1-4, entities 1-4) share one display page
    that the firmware fills, which keeps the TFT small. ([ADR 0027](adr/0027-entity-weather-and-clock-pages.md))
20. **The firmware draws, the integration decides.** Pages like details show what the integration sends and report
    taps back; domain logic lives in the integration. ([ADR 0028](adr/0028-generic-details-page.md))
21. **One way to every page.** Pages beyond home form one ring that previous/next walk through.
    ([ADR 0029](adr/0029-qr-code-page-and-page-ring.md))
22. **English everywhere in the repositories.** Other languages are a display setting.
    ([ADR 0016](adr/0016-english.md))
23. **The integration does the maths, the panel draws.** Data is scaled, rounded and formatted in Home Assistant;
    the firmware gets ready-to-draw values (texts, points 0-255). ([ADR 0030](adr/0030-utilities-and-graph-pages.md))
24. **A light switch first.** Nothing on the screen (child lock, cleaning mode, a page, a crash of the display)
    stops the hardware buttons from switching their relays.
    ([ADR 0031](adr/0031-brightness-by-time-cleaning-mode-and-child-lock.md))
25. **Timers run on the panel.** Countdowns and timers tick on the ESP32 and need one message to start, none per
    second, so they keep time when the network is slow or Home Assistant restarts.
    ([ADR 0032](adr/0032-kitchen-timer.md), [ADR 0034](adr/0034-alarm-keypad-and-countdown.md))
26. **Secrets never stay on the panel.** An alarm code is passed to Home Assistant and forgotten; the panel stores
    no codes or tokens it does not need. ([ADR 0034](adr/0034-alarm-keypad-and-countdown.md))
27. **Climate control works offline.** The thermostat runs on the panel's own sensor and relay; Home Assistant
    only sets it. ([ADR 0033](adr/0033-thermostat-on-the-panel.md), [ADR 0057](adr/0057-measure-self-heating.md))
28. **The most important message wins.** Messages queue by priority; nothing urgent is replaced by something less
    urgent. ([ADR 0036](adr/0036-message-queue-with-priority.md))
29. **Firmware and display come as one release.** The display file is taken from the same tag as the firmware; a
    release is a deliberate step. ([ADR 0037](adr/0037-releases-and-versions.md))
30. **An edited layout never changes the contract.** The HMI editor moves, resizes and changes fonts; component
    names, order and IDs stay, so the firmware needs no change. ([ADR 0038](adr/0038-layout-as-data-for-the-hmi-editor.md))

## Decisions

See [adr/](adr/README.md).

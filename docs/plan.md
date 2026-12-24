# Plan

The road from 0.1 to 1.0, for this firmware and for its driver in
[nspanel-easy-integration](https://github.com/wizzard722/nspanel-easy-integration).
Each phase ends with something that works on a real panel. Each decision gets an ADR and, where it sets a rule
for later work, an architecture principle (`docs/adr/`, `docs/architecture.md`).

Estimates are in working sessions of a few hours, for one panel to test on.

## Phase 0 - Foundation (done, 0.1)

- ESPHome package, generic display (home, grid, notify), API v1 (`docs/api.md`).
- Timed messages with priority, wake, OTA of the TFT, PSRAM and full flash, optional Bluetooth proxy, themes as
  colour sets, decimal separator and units, NSPanel Easy compatible `notification_show` for RoomControl.
- CI: compiles the firmware (with and without Bluetooth proxy) and builds the TFT with nxwright.

## Phase 1 - On a real panel (1-2 sessions)

The tests to run on a real panel are in [panel-test.md](panel-test.md).

| Step | Done when |
| --- | --- |
| CI green: firmware compiles, TFT builds, generated IDs match | Both jobs pass on `main` |
| First install on one panel: backup, USB flash, TFT upload from the Sonoff screen | The home page shows the clock |
| Fast, stable TFT upload | Upload at 921600 baud with retries and a fallback to 115200. Done: text fonts with only Latin, Greek and symbols (`tools/make_fonts.py`), about 3.5 MB less. Left: measured time in the README |
| Event and action check from Developer Tools | Every action in `docs/api.md` tried by hand, every event seen |

### Findings from the first panel log (2026-12-21)

ESPHome 2026.12.2 on `nspanel-dev`, ESP32 rev3.1, log at INFO for about 8 minutes.

| Finding | Cause (as far as the log shows) | To do |
| --- | --- | --- |
| TFT upload fails: `Upload prep failed 0 ''` at 921600 baud; on 2026-12-23 also `Upload prep failed 1 ''` at 115200 | 0: ESPHome changes the UART rate right after writing the upload command, so the end of the command is lost and the display never answers (from the ESPHome 2026.12.2 source; not measured on the wire). 1: the display's late "OK" (0x01) to an older command was taken for the ready byte (0x05) | Done: display and UART change rate before the upload, the display's "OK" answers are off during it, a failed upload is retried at 115200 after a power cycle, and the log shows the progress in percent. Left: try 921600 on the test panel (remove `tft_upload_baud` from its YAML) |
| `api took a long time for an operation (5847 ms)` | The `upload_tft` action runs the upload inside the API call, so the call blocks until the upload ends | Done: the `tft_upload` script starts 100 ms after the action or button returns |
| `Bootloader supports SRAM1 as IRAM (+40KB)` | Not set in the package | Done: substitution `sram1_as_iram`, on by default since 0.11.0 (Paul's choice); a panel with a bootloader older than ESP-IDF 5.1 (OTA-only, e.g. from NSPanel Easy) would not start, so it must be set to `"false"` there |
| Log says version `0.1.0`, the release is 0.9.0 | `esphome > project > version` was never raised; the release check only reads `FIRMWARE_VERSION` in `nspanel_custom.h` | Done: version 0.9.0 in the YAML is the only place; `FIRMWARE_VERSION` is `ESPHOME_PROJECT_VERSION`, and the release workflow checks the YAML |
| Memory steady: heap free 197.6 KB, largest block 77.8 KB, PSRAM free 2.0 MB | No leak in 8 minutes; the boot screen says `psram: 2 MB found`, so the panel has 2 MB and nearly all of it is free | Check again over 24 hours and during a TFT upload |
| Boot screen waits about 90 s on step 4 of 6 | Step 5 needs `config_done` from the integration; the panel was not set up in the integration yet, so only the 90 s fallback took it to home | Done: after the time sync the log shows "Waiting for configuration from Home Assistant" and the panel goes to home 15 s later when none comes; a later configuration still applies. Without HA the 90 s fallback stays |
| `boot_timeout took a long time for an operation (74 ms / 118 ms)` | Every `boot_log` line calls `draw_boot`, which applies the theme and redraws the whole boot screen over the 115200 baud display UART | Done: a new log line only marks the log; every 250 ms the log rows that changed are sent, so lines that come together go in one pass. Nine rows scroll per line, so a pass can still be near 50 ms at 115200 baud |
| Panel temperature rises 18.2 to 18.5 °C in 6 minutes | Probably the panel warming up after the start | Built: the panel measures and corrects its self-heating after an hour without power ([ADR 0057](adr/0057-measure-self-heating.md)). Left: measure on the test panel (panel-test 4.3) |

## Phase 2 - Driver in the integration (3-5 sessions)

Done (integration ADR 0023 and later, merged 2026-12-08): every step below.

| Step | Notes |
| --- | --- |
| ADR in the integration that amends ADR 0002: a second firmware type | NSPanel Easy keeps working unchanged |
| Detect the firmware type (ESPHome project name `wizzard722.nspanel-custom-firmware`) | One coordinator per panel, a driver per firmware type |
| Turn a profile into API calls (`settings`, `theme`, `slot`, `grid_page`, `home_text`) | Pure functions next to `settings.py`, tested |
| Taps and hardware buttons run the profile's actions | Same behaviour as with NSPanel Easy |
| Repairs for an unknown `api_version` | As for NSPanel Easy |
| Firmware build and TFT upload per panel or all panels, from the NSPanels page | Reuses the ESPHome dashboard builds; TFT one panel at a time |
| Live preview from this repo's page sources | Like the NSPanel Easy preview (ADR 0012) |

## Phase 3 - Everything the integration can set today (6-10 sessions)

Done (firmware ADR 0026-0030, 2026-12-08), with *confirm* on buttons as a message with a *Yes* button in the
driver (2026-12-21). Font size per text, hiding zero values and unavailable buttons are not options of the
integration, so there is nothing to map yet.

Every option on the NSPanels page must work on this firmware too. Each row is a page or part of the display, an
API addition and a driver mapping.

| Integration option | Firmware work |
| --- | --- |
| Date and time formats, compact units, decimal separator, temperature unit, colours, font sizes | Mostly done; font size choice per text |
| Home page: weather, outdoor and indoor temperature (show/hide, colour), 4 values with icon and colour | Home redesign with value row |
| Home values with a 24-hour graph | Done: `graph` page (waveform), data pushed by the integration (ADR 0030) |
| Chips: up to 7 status icons | Chip row on home |
| Home page buttons: 7, icon size | Home redesign: 7 buttons (now 4 slots) |
| Button pages 1-4: title, up to 8 buttons, confirm, state from another entity | 8 slots done; `confirm` page |
| Entity pages 1-4: up to 8 entities with values, alignment, icons | `entities` page |
| Details pages (long press): light, cover, fan, climate, media player, vacuum, water heater, select, timer | One page each, values from the integration |
| Climate: main entity, chip, two own buttons, climate and water heater values | `climate` page |
| Panel sensor calibration, own thermostat on the panel's sensor | Thermostat in the firmware (see phase 4) |
| Tap behaviour: switch or open details; long press opens details | `tap` event already carries `short`/`long` |
| QR code page: title, fixed value, entity | Done: `qrcode` page (ADR 0029) |
| Utilities page: grid, home, 6 groups with flow direction | Done: `utilities` page (ADR 0030) |
| Screensaver: clock while sleeping, font size, colours, wake-up sensors | `screensaver` page; `wake` action exists |
| Notification icon on home | Icon on home while a message waits |
| Hardware buttons: entity, label, colour, bars, click, double click, long press | Bars on home; double click in `hw_button` |
| Unavailable buttons, hide zero values, calendar chip lead time | Display flags in `settings` |
| Weather pages: today and 4 days, maximum first | `weather` page (5 days) |
| System: sun zone (day/night icons), automation buttons, icon colours, timings | Integration side; icon colours via `theme` |

## Phase 4 - New features (6-10 sessions)

| Feature | Notes |
| --- | --- |
| Works without Home Assistant | Done (ADR 0023): relays and buttons keep working, no reboot without HA, "Home Assistant offline" in the status line |
| Thermostat on the panel | Done in the firmware (ADR 0033): `climate` on a chosen relay with the NTC, calibration offset |
| Child lock and cleaning mode | Done in the firmware (ADR 0031): cleaning mode for a set time, child lock as a switch; unlock by holding the left hardware button 5 s |
| Diagnostics page | Done (ADR 0035): hold the clock on home |
| Languages and themes | Done: on-screen texts in English or Dutch (`language` in `settings`); themes by name, sent with one `theme` action (integration ADR 0025) |
| Night clock, brightness by time of day, wake on motion | Done in the firmware (ADR 0031): night brightness window, checked by the panel every minute; wake on motion in the driver |
| Priority messages with confirm | Done in the firmware (ADR 0036): queue by priority, action button; driver and RoomControl use `level` and `notify_closed` |
| Doorbell popup | Done in the firmware (ADR 0036): `doorbell` level with chime and an action button; no camera |
| Alarm with PIN | Done in the firmware (ADR 0034): `alarm` page; the code goes to HA, never checked on the panel |
| Countdown when the alarm is armed | Done in the firmware (ADR 0034). `countdown` action (title, seconds): a full-screen countdown that runs on the panel itself (no message per second); a tap on *Use panel* hides it and leaves a small countdown chip on top, so the panel stays usable; `countdown_cancel` when the alarm is disarmed. The driver starts it on the alarm's `arming` state |
| Energy and waste | Done: slots and the utilities page (ADR 0030) |
| Timer and kitchen timer | Done (ADR 0032): `timer` page with the buzzer, runs on the panel |
| Room-aware panels and RoomControl | Done (integration ADR 0031): the panel's area picks a profile template; RoomControl's rooms, messages, doorbell and alarm go to the panels of that room |
| RoomControl alarm clocks on the panel | Done in the driver (integration ADR 0027): slot on the clock's switch; long press or the *Stop* button of the ringing message stops it |
| Backup and restore of panel settings | Done: every custom firmware setting lives in the profile or the panel's own settings, which the integration's backup (ADR 0021) holds; the panel keeps only what the integration resends |

## Phase 4b - HMI editor (5-8 sessions)

Change the screens without code, from the NSPanels page in Home Assistant.

| Step | Notes |
| --- | --- |
| Layout as data | Done (ADR 0038): `layout/layout.json` written, `layout/overrides.json` applied with checks. Not done on purpose: moving the layout itself from `tools/gen_pages.py` into JSON would give the editor nothing more, since everything it may change already goes through `overrides.json`, and the IDs must stay in code (ADR 0004) |
| Editor in the NSPanels page | Done (integration ADR 0029): select, drag, resize (2 px steps) and pick fonts on a 480 x 320 canvas with the EU bezel hatched; Save and Download overrides.json. Done (ADR 0038 amendment, 2026-12-21): theme roles and icons. Adding slots and pages stays a code change: new components move the IDs |
| Checks while editing | Done (ADR 0038): the same rules in the generator, the integration and the editor: nothing past x = 450, no overlap of touch areas, names and order fixed |
| Build | Now: overrides.json into `layout/`, CI builds the TFT, *Upload display* installs it. Later: nxwright on the HA host |
| Preview | The same drawing code as the live preview (integration ADR 0012) |

## Phase 5 - 1.0 (1-2 sessions)

Release notes, install guide with pictures, migration from NSPanel Easy and back, version tags so that the
integration can pin a firmware release.

Done (ADR 0037): `CHANGELOG.md`, [install.md](install.md), [migration.md](migration.md), the *Release* workflow
(tag + GitHub release with the TFT), `firmware_ref` for a fixed release. Left: pictures in the install guide (need
a real panel), and the panel tests. v1.0.0 is a normal release before those tests, at Paul's choice.

## Total

About 22 to 37 sessions. Phases 3 and 4 can be split into small releases, one page or feature at a time.

## Decided (2026-12-07)

1. Home page follows the integration: 7 buttons, 4 values and chips (phase 3 redesign).
2. Button pages have 8 slots (4 x 2), as the integration's button pages. Done in 0.1.
3. Doorbell popup first with text and buttons, without a camera picture.
4. The TFT and the firmware package ship with the integration, which serves the TFT from Home Assistant (ADR 0019).

See [ADR 0021](adr/0021-screen-layout.md).

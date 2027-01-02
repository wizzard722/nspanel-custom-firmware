# Architecture Decision Records

Every decision with lasting consequences gets an ADR. New ADR: copy `template.md`, give it the next number and
set the status to *Proposed* until it is accepted.

| No. | Title | Status |
| --- | --- | --- |
| [0001](0001-own-firmware.md) | Own firmware instead of NSPanel Easy | Accepted |
| [0002](0002-esphome-nextion-component.md) | ESPHome's own nextion component, no external component | Accepted |
| [0003](0003-display-source-as-text.md) | The display as text, compiled with nxwright | Accepted |
| [0004](0004-one-layout-source.md) | One layout source for the pages and the component IDs | Accepted |
| [0005](0005-panel-only-draws.md) | The panel only draws; the integration decides | Accepted |
| [0006](0006-own-api.md) | Own API over ESPHome events and actions, versioned | Accepted |
| [0007](0007-panel-asks-for-config.md) | The panel asks for its configuration | Accepted |
| [0008](0008-timed-priority-messages.md) | Messages with a timeout, a level and a confirm | Accepted |
| [0009](0009-easy-compatible-notifications.md) | NSPanel Easy compatible message actions | Accepted |
| [0010](0010-themes.md) | Themes as colour sets, sent at runtime | Accepted |
| [0011](0011-everything-configurable.md) | Everything configurable from the integration | Accepted |
| [0012](0012-use-all-memory.md) | Use all of the panel's memory | Accepted |
| [0013](0013-bluetooth-proxy-optional.md) | Bluetooth proxy as an optional package | Accepted |
| [0014](0014-tft-upload.md) | Fast and stable TFT upload | Accepted |
| [0015](0015-ota-per-panel-or-all.md) | Updates per panel or for all panels | Accepted |
| [0016](0016-english.md) | English for every text in the repositories | Accepted |
| [0017](0017-ci-builds.md) | CI compiles the firmware and builds the TFT | Accepted |
| [0018](0018-mit-license.md) | MIT license with attribution | Accepted |
| [0019](0019-ship-with-the-integration.md) | Ship the TFT and the firmware package with the integration | Accepted |
| [0020](0020-encryption-optional.md) | Encrypted connection, on by default, can be switched off | Accepted |
| [0021](0021-screen-layout.md) | Screen layout follows the integration's options | Accepted |
| [0022](0022-built-for-the-esp32-d0wd-v3.md) | Built for the ESP32-D0WD-V3, and as little work for it as possible | Accepted |
| [0023](0023-robust-boot-and-connection.md) | Boot and connect robustly, keep working without Home Assistant | Accepted |
| [0024](0024-live-configuration.md) | Change everything live, restart as little as possible | Accepted |
| [0025](0025-boot-screen.md) | Boot screen with device info and a start-up log | Accepted |
| [0026](0026-home-screen-layout.md) | Home screen: 7 buttons, 4 values and 7 chips | Accepted |
| [0027](0027-entity-weather-and-clock-pages.md) | Entity pages, a weather page and a clock screensaver | Accepted |
| [0028](0028-generic-details-page.md) | One generic details page, controls defined by the integration | Accepted |
| [0029](0029-qr-code-page-and-page-ring.md) | A QR code page, and one ring of pages | Accepted |
| [0030](0030-utilities-and-graph-pages.md) | A utilities page, and a graph page for home values | Accepted |
| [0031](0031-brightness-by-time-cleaning-mode-and-child-lock.md) | Brightness by time, cleaning mode and child lock | Accepted |
| [0032](0032-kitchen-timer.md) | A kitchen timer on the panel | Accepted |
| [0033](0033-thermostat-on-the-panel.md) | A thermostat on the panel | Accepted |
| [0034](0034-alarm-keypad-and-countdown.md) | An alarm keypad and a countdown that runs on the panel | Accepted |
| [0035](0035-diagnostics-page.md) | A diagnostics page | Accepted |
| [0036](0036-message-queue-with-priority.md) | A message queue with priority, and a doorbell message | Accepted |
| [0037](0037-releases-and-versions.md) | Releases and versions | Accepted |
| [0038](0038-layout-as-data-for-the-hmi-editor.md) | Layout as data for the HMI editor | Accepted |
| [0039](0039-automatic-tft-update.md) | Automatic TFT update after the start | Accepted |
| [0040](0040-display-at-921600-baud.md) | The display runs at 921600 baud | Accepted |
| [0041](0041-screens-as-the-mockups.md) | Home, buttons, climate and media look like the mockups | Accepted |
| [0042](0042-swipe-on-every-page.md) | Swipe on every page in the ring | Accepted |
| [0043](0043-settings-as-entities.md) | Settings of the panel as entities, dimming and sleep | Accepted |
| [0044](0044-timer-buttons-and-stopwatch.md) | The hardware buttons set the timer, and a stopwatch | Accepted |
| [0045](0045-alarm-clocks-on-the-panel.md) | Alarm clocks set on the panel | Accepted |
| [0046](0046-swipe-down-and-up.md) | Swipe down for the thermostat, up for the settings | Accepted |
| [0047](0047-keep-working-without-home-assistant.md) | Keep working without Home Assistant | Accepted |
| [0048](0048-background-pictures.md) | Background pictures, chosen as a theme | Accepted |
| [0049](0049-qr-code-button-on-home.md) | A button for the QR code on home | Accepted |
| [0050](0050-dim-by-sliding-on-a-tile.md) | Dim a light by sliding on its tile | Accepted |
| [0051](0051-brightness-as-a-bar-in-the-tile.md) | The brightness of a light as a bar in its tile | Accepted |
| [0052](0052-curtains-screens-and-awnings.md) | Curtains, screens and awnings: in the tile and on a page of their own | Accepted |
| [0053](0053-alarm-page-as-the-mockup.md) | The alarm page as the mockup | Accepted |
| [0054](0054-slider-on-the-details-page.md) | A slider on the details page, for the speed of a fan | Accepted |
| [0055](0055-screensaver.md) | A screensaver that moves, with weather or pictures | Accepted |
| [0056](0056-alarm-button-on-home.md) | A button for the alarm on home, beside the QR code | Accepted |
| [0057](0057-measure-self-heating.md) | The panel measures its own self-heating | Accepted |
| [0058](0058-relay-fallback.md) | A hardware button switches its relay while Home Assistant is away | Accepted |
| [0059](0059-places-on-home.md) | A chosen place for each item on home | Accepted |
| [0060](0060-dim-with-the-hardware-buttons.md) | Dim a light with the hardware buttons after a long press | Accepted |
| [0061](0061-weather-page-as-the-home-assistant-card.md) | The weather page as the Home Assistant card, with icons in colour | Accepted |
| [0062](0062-weather-page-only-from-home.md) | The weather page opens only from home | Accepted |
| [0063](0063-message-page-with-a-ring.md) | The message page with a ring, the time and the time left | Accepted |
| [0064](0064-start-the-timer-again.md) | Start the kitchen timer again with the same time | Accepted |
| [0065](0065-display-as-a-light.md) | The display as a light, for its power use | Accepted |

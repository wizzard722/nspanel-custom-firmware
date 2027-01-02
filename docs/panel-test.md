# Phase 1: tests on a real panel

Everything below was built and compiled in CI, but not yet run on a Sonoff NSPanel EU. Work through the list in
order; each step names what to check and where to look when it fails. Note the result per step (OK, or what you
saw) so it can be fixed.

## Before you start

- A Sonoff NSPanel EU (black or white), flashed once over serial with any ESPHome firmware, or a USB-serial adapter
  for the first flash.
- Home Assistant with the ESPHome add-on (dashboard) and the NSPanel Control integration, v0.34.0b4 or
  later.
- A copy of `examples/nspanel-woonkamer.yaml` in the ESPHome dashboard, with `wifi_ssid`, `wifi_password` and
  `api_encryption_key` in `secrets.yaml`.
- Keep the ESPHome log open (dashboard, **Logs**) during every test.

## 1. Flash and start

| # | Step | Expected | When it fails |
| --- | --- | --- | --- |
| 1.1 | Install the firmware (serial the first time, then OTA). | Compiles and uploads; the panel restarts. | Compile log in the dashboard. |
| 1.2 | Watch the log right after the restart. | `boot: Reset reason ...`, `psram: 2 MB found`, `esp32: ESP32 rev3.x`. | No PSRAM: check the board is an NSPanel EU (ESP32-D0WD-V3). |
| 1.3 | Upload the TFT: button **Upload TFT** on the device page. | Progress in the log (`Upload: 42.10%`), about 1-2 minutes at 921600 baud; the display restarts. If the upload fails, the log says so and the panel retries at 115200 by itself (5-10 minutes). | Set `tft_upload_baud: "115200"` and retry; note the error. |
| 1.4 | Look at the display after the upload. | Boot screen: "Starting up", step bar, device facts left, log lines right (monospaced). | Photo of the screen. |
| 1.5 | Wait. | Steps fill up: display, Wi-Fi, Home Assistant, time, configuration, ready; then home. | Which step stays empty; log lines on the screen. |
| 1.6 | With an older TFT on the display, restart the panel and wait. | About a minute after home shows, the log says `automatic TFT update, try 1 of 2` and the upload starts; afterwards both versions are the same and no upload follows. | Log from the restart on. |
| 1.7 | Set `tft_url` to a file that does not exist, with an older TFT on the display. | The log says `TFT file not available`; the display keeps working and the panel does not restart. | Log. |
| 1.8 | Set `tft_url` to the TFT of release `v0.11.0` (it has no `.version` file). | Two uploads, then `no automatic TFT update (2 of 2 tries used`; no more restarts. | Switch off **Automatic TFT update**; log. |

## 2. Home Assistant and the integration

| # | Step | Expected | When it fails |
| --- | --- | --- | --- |
| 2.1 | ESPHome device in HA. | Entities: Relay 1/2, Left/Right button, Temperature, Device name, Theme, Config version, API version, Firmware version, TFT version (both the same), Upload TFT, Restart. | Encryption key in the ESPHome integration. |
| 2.2 | NSPanel Easy integration offers the panel. | Discovery card; setup with a profile. | Model must be `nspanel-custom-firmware`. |
| 2.3 | Integration diagnostics, sensor **Compatibility**. | `compatible`, API version 1. | Repairs issue `custom_api_unsupported`. |
| 2.4 | Home screen. | Room name, clock, date, weather icon, temperatures, values, chips, 7 buttons. | Which part is empty. |
| 2.5 | Read the ESPHome log during a start, then save the profile in NSPanel Control. | `api: NSPanel Control config 1 loaded`, then the same line with a higher number. No `Home Assistant event ... dropped`. | Log from the start; the integration's diagnostics. |

## 3. Pages and touch

| # | Step | Expected |
| --- | --- | --- |
| 3.1 | Swipe left on home, then tap a button. | The page dots move; the entity toggles and its tile changes colour within a second. |
| 3.2 | Hold a light button (0.8 s). | Details page: state, brightness, buttons On/off, Dimmer, Brighter work. Back returns. |
| 3.3 | Swipe left again and again, then right; tap left and right of the dots; tap the title. | All pages in one ring, also when the swipe starts on a text; no tile is tapped by a swipe. The title goes home. The log says `Swipe: page 2 of 5`. |
| 3.3a | Climate page: tap + three times, then a mode. | The arc and the number follow each tap; Home Assistant gets one new target, then the mode. |
| 3.3b | Media page: play/pause, tap and drag on the volume bar. | The player follows; the time counts on. |
| 3.3c | Let the screen go off, send a message with `notify`. Then let it go off again and touch it. | The message wakes the screen. After the touch every tile is complete. |
| 3.3d | Look at the tiles and the arc up close; note how fast a page fills. | No holes or left-overs; photos of home, a button page, climate and media. |
| 3.3e | Swipe through entities, utilities, timer, alarm and QR code; swipe on details and graph. Type on the alarm keys. | Every page has the title and dots at the top; details and graph go back; typing never changes the page. |
| 3.3ya | Alarm page: tap another mode, type a wrong code and the check, then the right one. Do it without a code too. Let the alarm go off and disarm it from the countdown. Look at it with a light theme too. | The keypad opens only when a code is needed. The integration's error shows in red until the next key; after the right code the page returns with the new mode lit. Leaving the keypad forgets the digits. |
| 3.3z | With `alarm_button` and `qrcode_button` on: tap both icons on home, also near their edges; arm and disarm. Do it with a background picture too. | The left one opens the alarm, the right one the QR code. The shield follows the alarm's colour. Neither page comes while swiping sideways. |
| 3.3f | Timer page: press the left and right hardware button, start it. Let it ring and press a hardware button. | Left adds an hour, right a minute; no relay switches; the button silences the timer. |
| 3.3f2 | Timer page: set 10 seconds, start, let it ring, tap once, then tap play. Pause it, tap reset, and reset again. | After the tap 10 seconds stand ready and play starts them again. The first reset brings 10 seconds back, the second zero. |
| 3.3h | Timer page: move a finger up and down over the hours, minutes and seconds, tap a dim number, then swipe sideways. | The number follows the finger, up is more; a tap picks the dim number; sideways changes the page. |
| 3.3g | Stopwatch page (action `stopwatch_page`): right button, wait, right button, left button; do the same on the screen. | It starts, stops and goes to zero; no relay switches. On home both buttons switch their relay again. |
| 3.3i | Alarm clocks page: switch a clock off and on, change its time with the wheels and the hardware buttons, its days, light, music and curtains, save. Make a new one. | RoomControl shows the same at once. Cancel changes nothing. No relay switches while a clock is open. |
| 3.3t | On home and a button page: move a finger from the top down, then up. | The thermostat opens and closes, back on the page where you were. A tap still works as before. |
| 3.3w | On a button page: move a finger slowly up and down on the tile of a light, also on one that is off, and one that cannot dim. | The percentage follows the finger, the light a moment later; down stops at 1%. The tile that cannot dim opens the settings or the thermostat. A tap still switches. |
| 3.3x | Set lights to 1%, 12%, 30%, 80% and 100%, also with a background picture; slide fast over a tile. | A yellow bar as high as the brightness, also at 1%. Texts and icon are sharp where the bar crosses them. The bar keeps up with the finger without flicker, and no `Serial buffer overflow` in the log. |
| 3.3y | With an integration that sends `slot_cover`: slide down and up on the tile of a curtain or screen, slowly and with a pause. | Grey from the top (a screen) or from both sides (curtains) follows the finger. The motor starts once, after the finger rests; the tile then follows the real position. |
| 3.3z | Hold that tile. Move a finger over the window, tap open, stop and close, swipe sideways beside the window. | The fabric follows the finger without flicker, the motor starts when the finger leaves; a curtain closes from both sides, a screen from the top. The swipe goes back. |
| 3.3v | On home: swipe sideways through all pages, twice, also a little slantwise. | The thermostat and the settings never show. |
| 3.3u | On home: move a finger from the bottom up. Change the brightness and a time, then move down. | The settings open; the brightness changes at once; both show in Home Assistant; back on home. |
| 3.4 | Swipe through all pages, then tap the weather icon on home and swipe left or right there. | No weather page while swiping. The tap opens it, with 5 days and without dots; the swipe goes home. |
| 3.4c | Look at the icons on that page, in a dark and a light theme, and wait until the weather changes. | Each icon in its colours (sun yellow, cloud grey, rain blue), with clean edges where the colours meet; no remains of the old icon. |
| 3.4a | Turn the forecast off in the integration. Tap the weather, then choose wake-up page "Weather" and let the panel sleep and wake. | The tap does nothing; the panel wakes on home. |
| 3.4b | Give home a gap and a fifth value (needs an integration that sends `home_places`), and use a thermometer as a status icon. | Every item in its place, the gap empty, a tap opens the right value. The icon is as large as the Wi-Fi icon and readable. |
| 3.5 | Set "Clock screensaver after" to 20 s. | After 20 s without touch: the clock page; a touch goes home. |
| 3.6 | Change the theme on the NSPanels page (e.g. Linen). | Colours change at once, no restart. |
| 3.6b | Choose each theme with a background picture, then a plain one. | The picture is behind home and the button pages; all texts stay readable and none has a block of one colour around it. With the plain theme it is gone. |
| 3.6c | With a picture: switch lights, let a minute pass, use a long room name. | Only what changed is drawn, no remains of the old text; the long name ends before the page dots, on one line. |
| 3.6d | Set `log_level: DEBUG` and swipe between home and the button pages, with a picture and with a plain theme. | Lines such as "Page home drawn in 150 ms, background polder"; note both times. |
| 3.6e | Turn on the QR code button (action `qrcode_button`) and tap it on home, also with Home Assistant stopped. | The QR code opens; the cross goes back. Without a QR code there is no button. |
| 3.7 | Set housing colour White. | The live preview shows a white panel. |
| 3.8 | Turn on the utilities page with a grid and a solar group. | 8 tiles at most; values follow; the arrow turns with the power direction. |
| 3.9 | Tap a home value that has a graph. | Graph page: the 24-hour line fills the chart at once (no stray points), with now/highest/lowest/mean. Back returns home. |
| 3.10 | Open the graph page, wait for the screensaver, touch, open it again. | The line is drawn again, without gaps. |

## 4. Hardware

| # | Step | Expected |
| --- | --- | --- |
| 4.1 | Short press left/right button. | Relay switches; the bar at the bottom of home follows. Event `hw_button` in HA. |
| 4.2 | Long press (0.8 s). | Event with `action: hold` while you still press and `long` on release; the relay does not switch. |
| 4.2a | With a button for a light that can dim (needs an integration that sends `details_dim`): hold the button, release, then press and hold left and right. | The light opens while you hold; minus and plus stand above the buttons. A press goes to the next ten, holding goes on, from 1 to 100%, never off. The light follows without jumps of the bar. Note whether 5 s for the whole range feels right. |
| 4.2b | Leave the buttons alone; then do it again from the screensaver and from a screen that is off. | Home after 10 s. From the screensaver and the dark screen the light opens too. |
| 4.3 | With the panel mounted and connected to Home Assistant for 10 minutes or more: power off for at least 75 minutes, then on. Leave the heating as it is and do not restart it for an hour. | Log: "Power was off for at least ... measuring the self-heating", an hour later "Self-heating measured"; the number Self-heating has that value. |
| 4.3a | Look at the Temperature history of that hour, and restart the panel afterwards. | The restart gives no jump and no new measurement. Until Self-heating has a value the history shows the panel's own warm-up curve; note how long it takes to level off. |
| 4.4 | Send a notification (action `notify`, `timeout_s: 10`, `level: warning`, `beep: true`). | Page with a ring and a warning icon, the time, a beep; the seconds at the top right count down, the bar shrinks and after 10 s the page before returns. |
| 4.4a | Send three with other levels, one with `action` and one with a long text. Tap OK on the left and on the right half, then the action. | "1/3" at the top; each level its own icon and colour; words are not broken. OK works on its whole width; the action closes with reason `action`. |
| 4.4b | In RoomControl: General settings, NSPanels, switch on and press Test twice, the second time with quotes in the text. | The second message replaces the first, shows its quotes, and goes away after the seconds set there. |
| 4.5 | Do not touch the screen. | Dims after 30 s, off after 60 s; a touch wakes it on home at full brightness. |
| 4.6 | Set "Display brightness sleep" to 10 and wait 60 s. | The clock at 10%; a touch opens home at full brightness. |
| 4.6a | Watch the light "Display" while the panel dims and goes off; turn it on, set it to 60%, turn it off, touch the screen. | It follows within a second: 100%, 25%, off. On wakes the panel, 60% becomes "Display brightness", off makes the screen dark until the touch. |
| 4.6b | Turn off all lights of the panel's room with a light action on the area. | The screen goes off with them; a touch wakes it. With the entity "Display" in another area it stays on. |
| 4.7 | Change "Timeout dimming" and "Display brightness", restart the panel. | Both keep their values after Home Assistant has connected. |
| 4.7b | Set "Timeout sleep" to 300 and "Timeout screensaver" to 20, wait 20 s, then a few minutes. | The clock with the weather; it moves every minute without remains of the old one. A touch opens the wake-up page. |
| 4.7c | Choose "Pictures" with "Screensaver picture time" 1, then each picture. | Another picture every minute, all texts readable. Note whether the change of the minute flashes. |

## 5. Robustness

| # | Step | Expected |
| --- | --- | --- |
| 5.1 | Start the kitchen timer, then stop Home Assistant for 5 minutes. Swipe through all pages. | Status "Home Assistant offline" with the time; tiles and values are grey; the timer, clock, settings and relay buttons work and are not grey. |
| 5.1b | Tap a grey tile, a grey value and a button on details. | The title shows "HA offline" with the time for 3 s; nothing else happens, also not later. |
| 5.1c | Tap a tile for a relay of the panel (needs an integration that sends `slot_relay`). | The relay switches and the tile follows. |
| 5.1d | With Home Assistant still off, power the panel off and on. | Home after about 30 s, with your theme, room name, buttons (grey) and the right time. |
| 5.1e | With a button for a light in Home Assistant and its relay fallback on (needs an integration that sends `relay_fallback`): press it with Home Assistant on, off, and off after a restart of the panel. | On: the light switches, not the relay. Off: the relay switches and the bar on home follows it. |
| 5.2 | Start Home Assistant again. | Status clears; everything gets its colour and fresh values, without a restart and on the page that was open. |
| 5.3 | Start a timer of 25 minutes and switch off Wi-Fi for 20 minutes. | The panel does not restart, the timer runs on; it reconnects by itself. |
| 5.4 | Power off and on. | Boot screen, then home within about 30 s; relays as before (restore). |
| 5.5 | Remove `wifi_ssid` from the YAML (example `nspanel-setup-on-panel.yaml`), install. | The panel shows "Wi-Fi setup" with the hotspot name; after choosing a network it connects and keeps it. |
| 5.6 | Bluetooth proxy add-on on (optional). | BLE devices appear in HA; TFT upload still works. Home shows a Bluetooth icon beside Wi-Fi; it goes away when Home Assistant stops. |

## Report

Send the list with results, the ESPHome log of the first boot, and photos of the boot screen and home. Issues are
fixed in the firmware and the driver, then the step is tested again.

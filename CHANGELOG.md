# Changelog

Versions follow [Semantic Versioning](https://semver.org): the major number changes when the API
([docs/api.md](docs/api.md)) changes in a way an older integration cannot follow.

## 1.0.8

CI compiles it; these changes have not run on a real panel yet ([docs/panel-test.md](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.8/docs/panel-test.md), steps 4.6a and 4.6b).

**Updating:** set `firmware_ref` and the tag after `@` in every `packages` line to `v1.0.8`, the same everywhere. The panel
uploads the matching TFT by itself, about a minute after the new firmware has started. It needs ESPHome 2026.11 or later.

- The light "Display" is under "Controls" on the device page, no longer under "Configuration". Turning off all lights of
  the panel's area now also turns the screen off, until a touch; give the entity another area to prevent that.
- The climate entity "Thermostat" is no longer in Home Assistant. It is the panel's own thermostat for a heater on one of
  its relays, and does nothing without one. Who uses it keeps the entity with the substitution
  `thermostat_internal: "false"`. The climate page on the panel does not change.

## 1.0.7

CI compiles it; it has not run on a real panel yet
([docs/panel-test.md](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.7/docs/panel-test.md), steps 4.6a and 4.6b).

**Updating:** set `firmware_ref` and the tag after `@` in every `packages` line to `v1.0.7`, the same everywhere. The panel
uploads the matching TFT by itself, about a minute after the new firmware has started. This version needs ESPHome
2026.11 or later.

- The display is a light entity, "Display": on or off and its brightness at this moment, also when dimmed or asleep.
  [Powercalc](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.7/docs/install.md#power-use-with-powercalc) can estimate the power use of the panel with it (ADR 0065).

## 1.0.6

CI compiles it and draws its screens on a simulated display; it has not run on a real panel yet
([docs/panel-test.md](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.6/docs/panel-test.md), steps 3.3f2 and 4.4).

**Updating:** set `firmware_ref` and the tag after `@` in every `packages` line to `v1.0.6`, the same everywhere. The panel
uploads the matching TFT by itself, about a minute after the new firmware has started. There is no release 1.0.4 or
1.0.5: their changes are in this one.

- A message that closes by itself counts down at the top right how long it still stays, behind the time it came (ADR 0063).
- The kitchen timer can start again with the same time: after it has rung, or after a reset, it stands at the time it was
  started with instead of zero. A second reset clears it (ADR 0064).
- `timer_stop` also stops the ringing, and the `reset` event carries the time that stands ready.
- Messages have a new look: a ring with an icon in the colour of the level, the time the message came, and a bar that
  shows how long it stays (ADR 0063). OK and the action are large rounded buttons.
- A long message is broken between words, no longer in the middle of one.

## 1.0.3

CI compiles it and draws its screens on a simulated display; it has not run on a real panel yet
([docs/panel-test.md](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.3/docs/panel-test.md), step 3.4).

**Updating:** set `firmware_ref` and the tag after `@` in every `packages` line to `v1.0.3`, the same everywhere. The panel
uploads the matching TFT by itself, about a minute after the new firmware has started.

- The weather page is no longer among the pages you swipe through, and has no page dots. A tap on the weather on home
  opens it, and there a swipe to the side goes home (ADR 0062). **Wake-up page** can still be "Weather".

## 1.0.2

CI compiles it and draws its screens on a simulated display; the new weather page has not run on a real panel yet
([docs/panel-test.md](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.2/docs/panel-test.md), step 3.4c).

**Updating:** set `firmware_ref` and the tag after `@` in every `packages` line to `v1.0.2`, the same everywhere. The panel
uploads the matching TFT by itself, about a minute after the new firmware has started.

- The weather page looks like the weather card of Home Assistant: the weather now above the five days, with the
  temperature, the high and low of today, the state and the source. The rain of each day stays (ADR 0061).
- The weather icons on that page are in colour: yellow sun, grey clouds, blue rain; also in the light themes.
- New action `weather_now` for the upper part. It needs a version of NSPanel Control that sends it; with an older one the
  page shows the icon and temperature of home there, without state and source.

## 1.0.1

CI compiles it and draws its screens on a simulated display; what is new has not run on a real panel yet
([docs/panel-test.md](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.1/docs/panel-test.md)).

**Updating:** set `firmware_ref` and the tag after `@` in every `packages` line to `v1.0.1`, the same everywhere. The panel
uploads the matching TFT by itself, about a minute after the new firmware has started. The new actions need a version of
NSPanel Control that sends them; with an older one the rest works as before.

- Without a forecast the weather page stays closed: a tap on the weather on home does nothing, and with **Wake-up page**
  on "Weather" the panel wakes on home. Before, both opened an empty page.
- New action `relay_fallback`: a hardware button that controls something in Home Assistant switches its own relay while
  Home Assistant is away, also after a restart (ADR 0058).
- New action `home_places`: a chosen place on home for the indoor temperature and each value, with empty places in
  between (ADR 0059). Home has a fifth value.
- The status icons at the top of home are as small as the Wi-Fi icon. The TFT is about 0.6 MB larger, because the small
  icon font now holds every icon.
- A long press on a hardware button can open the light of that button, while the button is still held. There the left button
  dims down and the right one dims up, a press by steps and held it goes on; unused for a while the panel goes home (ADR 0060).
  New: `hw_button` with `hold`, and the action `details_dim`. The back key of the details page is narrower.
  With the child lock on, the buttons work as before.

## 1.0.0

The first main release. CI compiles it and draws its screens on a simulated display. Only parts of it ran on a real panel so far;
the list to go through is
[docs/panel-test.md](https://github.com/wizzard722/nspanel-custom-firmware/blob/v1.0.0/docs/panel-test.md). It is everything of test builds 0.12.2 to 0.13.23
below, which were never released, so this is the update from 0.11.0.

**Updating**

- Update the firmware; about a minute after it has started, the panel uploads the matching TFT by itself.
- Set `firmware_ref` and the tag after `@` in every `packages` line to `v1.0.0`. They must be the same.
- Use NSPanel Control (the integration) v0.34.0b4 or later: with v0.33.0 or older, dimming with the alarm overwrites
  **Display brightness**. Pages the integration does not know yet stay away; the rest works.
- From 0.10.0 or older, first read the warning about `sram1_as_iram` under 0.11.0: a panel that was never flashed over USB
  with this firmware may not start any more without `sram1_as_iram: "false"`.
- If you set **Temperature offset** to correct self-heating, set it back to 0 once **Self-heating** has a value.

**Screens**

- Home, button pages, thermostat and media look like the mockups. Swipe sideways through the pages, down for the
  thermostat, up for the settings of the panel.
- Five background pictures, each a theme with its own colours.
- Lights: slide on a tile to dim; a yellow bar shows the brightness.
- Curtains, screens and awnings: slide on their tile, or on a window on a page of their own.
- Fans: a slider for the speed on the details page.
- Alarm: the modes in one bar, the keypad only when a code is needed, and a button on home in the colour of the alarm.
- A button on home for the QR code.
- Screensaver: a clock that moves, with the weather or on the background pictures. Off by default (**Timeout
  screensaver**).
- Kitchen timer with wheels, a stopwatch, and the alarm clocks of RoomControl.
- A Bluetooth icon beside Wi-Fi while the Bluetooth proxy works.

**Behaviour**

- The panel keeps working while Home Assistant or Wi-Fi is away, also after a restart.
- It measures how much it warms its own temperature sensor and corrects for it.
- Brightness, times, sound and the page after sleep are entities in Home Assistant. The screen now dims to 25% after 30 s;
  **Timeout dimming** 0 stops that. After sleep the panel opens home.
- Less memory in use: with the Bluetooth proxy RAM went from 74.4% to 55.0% (measured in 0.13.10).
- Fixed: `Serial buffer overflow` and half-drawn pages, events lost during the start, messages that waited behind an
  older one, texts with a quote that did not appear, and a TFT of another version that was uploaded.

## 0.13.23

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.22 below, and:

- The panel measures how much it warms its own temperature sensor and corrects for it: after more than an hour without
  power it compares the first minute with the reading an hour later. New number **Self-heating**, switch **Measure
  self-heating** (on by default), substitutions `self_heating_warmup_min` and `self_heating_off_min`. If you set
  **Temperature offset** to correct self-heating, set it back to 0 once Self-heating has a value.
  (ADR 0057)

## 0.13.22

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.21 below, and:

- The alarm page shows the modes as one bar: Off, Away, Home and Vacation or Night with an icon each, the current one lit
  (ADR 0053). The keypad is a page of its own that opens for the mode you tap, only when a code is needed.
- A button on home that opens the alarm page, in the colour of the alarm's state (action `alarm_button`, ADR 0056). With the
  QR code button too, both are an icon side by side, without a name. The alarm page then is not in the page ring.

## 0.13.21

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.19 below, and:

- Curtains close from both sides in their tile too, as on their page (ADR 0052).

## 0.13.19

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.15 to 0.13.18 below: curtains and screens, the alarm page, the fan
slider and the screensaver in one build.

## 0.13.18

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.14 below, and:

- A new screensaver: a large clock that moves every minute, with the weather or on the background pictures. Entities
  "Timeout screensaver" (0 = off, the default), "Screensaver" and "Screensaver picture time" (ADR 0055).
- The screensaver no longer comes while a countdown, kitchen timer or stopwatch runs, and `wake` ends it.
- After a touch on the screensaver the panel opens the "Wake-up page"; asleep with the backlight on it looks the same.

## 0.13.17

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.14 below, and:

- The details page can have a slider, for the speed of a fan (action `details_slider`, ADR 0054).

## 0.13.16

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.14 below, and:

- The alarm page looks as mockup 10 (ADR 0053): the state with an icon in its colour, a dot for each digit, round keys and
  mode buttons.
- New action `alarm_info`: the icon, a line such as "Away, since 08:12", the mode that is on, what the check does, and a
  refused code ("Wrong code").
- The check now sends the code; it only cleared the digits before. It shows when it is clear what it does.
- Digits typed are forgotten whenever the alarm page closes, also when the panel goes back to home by itself.
- `alarm_open` no longer clears digits on the open page. `countdown` sent again leaves a hidden countdown hidden.

## 0.13.15

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.14 below, and:

- Curtains, screens and awnings (ADR 0052). Their tile shows how far they are closed, and a finger moving up or down on it
  moves them (action `slot_cover`, event `cover`).
- A page for one curtain, screen or awning: a window on which the finger moves it, and open, stop and close (action
  `cover`). Both need an integration that sends these actions.

## 0.13.14

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.13 below, and:

- The Bluetooth icon on home is as small as the Wi-Fi icon beside it.

## 0.13.13

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.12 below, and:

- The tile of a light that dims shows its brightness as a soft yellow bar from the bottom edge, also while a finger slides
  on it (ADR 0051). Not when the light is off or Home Assistant is away.

## 0.13.12

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.11 below, and:

- The stopwatch shows hundredths of a second, also while it runs.

## 0.13.11

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.10 below, and:

- Moving a finger up or down on the tile of a light on the button pages makes it brighter or dimmer; the tile shows the
  percentage (action `slot_dim`, event `dim`, ADR 0050). On other tiles up and down work as before.
- A number of the timer or an alarm clock that turns with the finger no longer changes the page when the finger drifts to
  the side.

## 0.13.10

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.9 below and test build 0.13.8, and:

- Less internal RAM and flash in use. With the Bluetooth proxy: RAM from 74.4% to 55.0%, flash from 87.0% to 83.6%. The
  Bluetooth stack and the panel's own state now live in the 4 MB PSRAM (ADR 0012, ADR 0013).

## 0.13.9

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.7 below (not 0.13.8, a test build of another branch), and:

- With the QR code button on home, the QR code page is no longer one of the pages you swipe through and has no page dot.
  Swiping sideways on it, or its cross, goes home. Without the button nothing changes.

## 0.13.7

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.6 below, and:

- A Bluetooth icon beside the Wi-Fi icon on home while the Bluetooth proxy works: it is in the firmware, Home Assistant
  uses it and it scans. The status icons move one place to the left (ADR 0013).

## 0.13.6

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.5 below, and:

- The thermostat is no longer one of the pages you swipe through sideways, and has no page dot: only swiping down opens
  it, as only swiping up opens the settings. Swiping sideways on it goes back. With a climate entity of Home Assistant,
  swiping down shows that one, and the thermostat on the panel is set from Home Assistant.
- Up and down must be clearly vertical, so a slanting swipe to the side no longer opens the settings or the thermostat.
  Lifting the finger can no longer be read as a movement to the top.

## 0.13.5

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.4 below, and:

- A button on home opens the QR code page: an icon with a name, on the sixth place above the tiles (action
  `qrcode_button`, ADR 0049). It also works while Home Assistant is away.

## 0.13.4

Test build, released as part of 1.0.0. Not tested on a real panel. Holds 0.13.3 below, and:

- The automatic update only uploads a TFT of the firmware's own version. Firmware installed from a branch could get the
  branch's newer TFT, with empty pages and `Invalid variable name` in the log. The log now says that the firmware is older.
- The panel no longer stands still while it asks whether the TFT file is there (`a scheduled task took a long time`).

## 0.13.3

Test build, released as part of 1.0.0. Ran on a simulated display, not on a real panel. Holds 0.13.2 below, and:

- ESPHome shows the version in its log while it compiles: `NSPanel custom firmware 0.13.3`.
- The settings page shows the number of the running firmware beside its title.

## 0.13.2

Test build, released as part of 1.0.0. Ran on a simulated display, not on a real panel. Holds 0.13.1 below, and:

- Five background pictures behind home and the button pages (ADR 0048): canal houses in the evening, polder at sunset,
  horizon, dunes (light, for the white panel) and contour lines. Each is a theme with its own colours. A plain background
  stays the default. Needs an integration that offers these themes.
- The log at level DEBUG says how long the display took to draw a page.

## 0.13.1

Test build, released as part of 1.0.0. Ran on a simulated display, not on a real panel. Holds 0.12.2 to 0.12.5 and 0.13.0 below, and:

- The panel keeps working while Home Assistant is away (ADR 0047). What needs Home Assistant is grey, and a tap on it shows
  "HA offline" with the time in the title. Swiping, clock, timer, stopwatch, settings, the thermostat on the panel and the
  relays work as always.
- After a restart without Home Assistant the panel shows home with your theme, room name and buttons; before, it stayed
  empty. The clock then takes its time from the internet.
- No more restart after 15 minutes without Wi-Fi: only the radio restarts, so a timer runs on.
- When Home Assistant is back, the panel asks for everything again and stays grey until it has it.
- New action `graph_key`: **Detailed entity** also names the entity of an open graph.
- New action `slot_relay`: a tile for a relay of the panel also works without Home Assistant.

## 0.13.0

Test build, released as part of 1.0.0. Ran on a simulated display, not on a real panel.

- Swipe on every page you can browse: entities, weather, utilities, kitchen timer, alarm and QR code also have the title,
  page dots and Wi-Fi at the top now. Their home and arrow buttons are gone, which leaves larger rows and keys.
- The weather page is one of those pages as soon as Home Assistant sends a forecast. Tapping the weather on home still
  opens it.
- Details and graph: a swipe goes back, like the back button.
- On the kitchen timer and the alarm a swipe does not start on a key. A running timer runs on; while it rings, a swipe
  only silences it. Leaving the alarm page forgets the digits typed.
- Messages and the alarm countdown cannot be swiped away.
- Kitchen timer: hours, minutes and seconds are wheels that turn with the finger, up for more. The hardware buttons set
  the time too while the page is open (left adds an hour, right a minute); they do not switch the relays there (ADR 0044).
- New stopwatch page: start, stop and reset on the screen or with the hardware buttons. New action `stopwatch_page` and
  event `stopwatch`; the `timer` event has a new state `changed`.
- New pages for the alarm clocks of the room, kept by Home Assistant (RoomControl): switch them on or off, change their
  time, days, light, music and curtains, or make a new one (ADR 0045). New actions `wakeups`, `wakeup` and
  `wakeup_options`, and event `wakeup`. They need an integration that knows them.

## 0.12.5

Test build, released as part of 1.0.0, and not on a real panel yet.

- Move a finger from the top down on home, the button pages or the media page to open the thermostat; move it up to go
  back (ADR 0046). It shows the climate entity of the profile, or else the thermostat on the panel.
- Move a finger from the bottom up to open a new page with the settings of the panel: brightness, times, the page after
  sleep and the sound. Move it down to go back. A change shows on the entities in Home Assistant too.

## 0.12.4

Test build, released as part of 1.0.0, and not on a real panel yet.

- New sensors: **Current page**, **Detailed entity** and **Notification unread**.
- New settings on the device page (ADR 0043): **Display brightness**, **Display brightness dimmed**, **Display brightness
  sleep**, **Timeout dimming**, **Timeout page**, **Timeout sleep**, **Notification sound** and **Wake-up page**, and a
  **Factory reset** button (disabled by default).
- The screen now dims to 25% after 30 s without a touch. Set **Timeout dimming** to 0 to stop that.
- After sleep the panel opens home; before, it opened the last page again (**Wake-up page**: Last page).
- New action `night_now`: keeps the screen at **Display brightness dimmed**, for dimming with the alarm.
- What you set on these entities, and on **Temperature offset**, stays when the panel reconnects. The profile of NSPanel
  Control only changes it when its own value changes.

## 0.12.3

Test build, released as part of 1.0.0; tested on a simulated display, not on a real panel. For the messages of RoomControl, and others:

- Fixed: a new message sent with `notification_show` waited behind the one before, and `notification_clear` then closed
  both, so "Smoke!" could stay hidden behind "Car charging". A new one now replaces the one before, as on NSPanel Easy.
- `notification_clear` closes only that message. Messages of `notify`, such as a ringing alarm clock, stay.
- Fixed: a text with a quote (") or backslash did not appear at all, on every page. A line break in a text works too.
- A message or title that is too long ends in "…", and the count "(1/3)" always fits.
- Fixed: closing a message that came during the start brought the start-up screen back.

## 0.12.2

0.12.0 and 0.12.1 were test builds before this one; they were never released. Every build to install has its own number
now (ADR 0037), so the panel sees that the TFT is new and updates it by itself.

Test build, released as part of 1.0.0. The new screens ran on a simulated display, not on a real panel.

- Home, the button pages, the thermostat and a new media page look like the mockups (ADR 0041): tiles with the state on
  them, an arc for the temperature, page dots, the Inter typeface and the mockups' colours.
- Swipe left or right to change the page, or tap beside the page dots. Tap the title to go home.
- A swipe may start anywhere on these pages, also on a text; only on the volume bar the finger sets the volume. The log
  shows each swipe with the number of pages (`Swipe: page 2 of 5`) and each touch (`Touch: page 1, pressed 245, released 245`).
- Fixed: swiping did nothing on a real panel, because the display does not know where a finger is lifted. It now follows
  the finger, so the page changes while you swipe. A swipe may also start on the frame beside the picture. Moving up or
  down does nothing any more; it counted as a tap beside the page dots. The volume follows a sliding finger.
- Home has no buttons any more: they are on the page right after it. Button pages show 6 tiles; slots 7 and 8 follow on
  a page of their own.
- Every page of the ring except home has a cross at the top right that goes back to home; a touch near it counts too. The
  panel also goes back by itself after the time in the setting `home_after_s`.
- Fixed: after waking, the tiles, dots and bars were gone. The panel opens the page again when the display wakes.
- Fixed: no page dots on home. The display paints a changed text later than the commands after it, so the empty status
  icons came over the dots.
- The icon and name of an unavailable entity are readable on every theme.
- New actions `slot_info`, `home_value_label`, `climate` and `media`; the `detail` event has a field `value`. An
  integration that does not know them keeps working, with less on the tiles.
- Fixed: with a theme other than the compiled colours, empty dark tiles could stand on home and the page dots could be
  missing. The display now opens a page in the theme's background, instead of painting it again afterwards.
- Fixed: a message, alarm, countdown or kitchen timer did not wake a sleeping screen, because ESPHome drops commands
  while the display sleeps. States that changed during sleep now show after waking.
- A display that connects but does not become ready (seen with an older TFT after the update to 0.11.0) is woken and
  asked again after 15 s; before, home stayed empty and the automatic TFT update did not start.
- The TFT version is read again when the first answer is lost; it stayed unknown after a start, which could also start
  an automatic TFT update that was not needed.
- Fixed: `Serial buffer overflow` while a page is drawn, which left parts of it empty. Commands now wait in a queue until
  the display has room for them, and the page is drawn again if the display does report an overflow.
- Drawing no longer blocks the panel (`took a long time for an operation`), and what was still to be drawn on the old
  page is dropped when the page changes.
- Fixed: events sent before Home Assistant listens were lost, with the warning `Home Assistant event dropped` in the log.
  The panel now asks for its configuration as soon as Home Assistant listens, also when the display is not ready. An
  event that nobody can receive, such as a button press while Home Assistant is away, is not sent.
- The log says when the configuration from NSPanel Control has arrived, with its number
  (`NSPanel Control config 3 loaded`), and repeats whether there is one each time Home Assistant or a log viewer connects.

## 0.11.0

Update the firmware first; the panel then uploads the TFT by itself. Not all of this has run on a real panel yet.

**Before updating over Wi-Fi:** `sram1_as_iram` is now on by default. A panel that was never flashed over USB with this
firmware may have an old bootloader and would not start any more (only a USB flash brings it back). Set
`sram1_as_iram: "false"` in the `substitutions` of such a panel, unless its log says
`Bootloader supports SRAM1 as IRAM`.

- The TFT is about 2 MB smaller, so its upload takes about half the time: the 48 px icon font holds only the weather
  icons. The icon on the details page is 32 px now, and the HMI editor no longer offers the 48 px font.
- The display runs at 921600 baud in normal use (was 115200), so pages fill faster. The panel waits when 12 commands
  are on their way, so the display's buffer does not overflow.
- When the display does not answer, the panel tries 115200 and 921600 in turn: a display with an older TFT keeps
  working until its update. Firmware 0.10.0 or older cannot talk to this TFT.
- Automatic TFT update: after a firmware update the panel uploads the matching TFT by itself, about a minute after it
  has started. At most 2 uploads per firmware version, and none while the file cannot be reached. New switch
  **Automatic TFT update** (on by default), substitutions `tft_auto_update_delay` and `tft_auto_update_tries`.
- TFT upload: a stalled download no longer restarts the panel after 5 s, before the retries could run.
- Versions reported at start: the start-up log begins with the firmware version and says so when the TFT version is
  unknown; the ESPHome log shows one line with the firmware, TFT and ESPHome versions each time Home Assistant or a log
  viewer connects; the `boot` and `config_request` events carry `tft_version`.

## 0.10.0

Fixes from the first test on a real panel. The new upload path (progress in the log, 921600 baud, the retry and the
restart) and the protection against a rollback have not run on a real panel yet.

- TFT upload: when an upload fails, the panel power cycles the display and retries at 115200, and restarts when that
  fails too; the upload starts after the action has returned, so Home Assistant is not kept waiting.
- TFT upload: the ESPHome log shows the progress in percent, also with `log_level: INFO`.
- TFT upload at 921600 baud: display and ESP32 now change rate before the upload command, which was cut off by the
  change; answers to older commands no longer stop an upload (`Upload prep failed 1`).
- New substitution `sram1_as_iram` (off by default): 40 KB more IRAM on panels flashed over USB.
- The ESPHome project version is now the firmware version (it said 0.1.0).
- The TFT carries the version too. The device page in Home Assistant shows **Firmware version** and **TFT version**
  (read from the display), and the start-up log warns when they differ. A TFT from before 0.10.0 shows as unknown.
- Boot screen: with Home Assistant but no configuration, home follows 15 s after the time sync instead of 90 s;
  log lines are drawn together, at most every 250 ms.
- The text fonts hold Latin, Greek and symbols only (no Chinese, Korean and others): the TFT is about 3.5 MB
  smaller, so its upload is faster.
- Starting a TFT upload marks new firmware as good: a power cut during the upload no longer brings back the previous
  firmware ("OTA rollback detected").

## 0.9.0

First release for testing on a real panel (phase 1 of [the plan](docs/plan.md)). API version 1.

- Boot screen with device facts and a start-up log; Wi-Fi from `secrets.yaml` or set up on the panel.
- Home: room, 7 status chips, clock, weather, 4 values, 7 buttons, bars of the hardware buttons.
- Grid pages (4 x 8 buttons), entity pages (4 x 8), weather (5 days), clock screensaver, details page with up to
  6 controls, QR code page, utilities page, a 24-hour graph of home values; one ring of pages.
- Night brightness by time, cleaning mode, child lock (hold the left button 5 s to unlock).
- Kitchen timer, thermostat on a chosen relay with a temperature offset, alarm keypad with an arming countdown,
  diagnostics page.
- Messages queued by priority, with a doorbell level and an action button; NSPanel Easy's
  `notification_show` still works (RoomControl).
- Themes and colours live from Home Assistant; no restart for any setting.
- Encryption on by default, optional Bluetooth proxy; built for the ESP32-D0WD-V3.

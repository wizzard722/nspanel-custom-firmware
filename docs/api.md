# API contract, version 1

How the NSPanel custom firmware and the Home Assistant integration
([nspanel-easy-integration](https://github.com/wizzard722/nspanel-easy-integration)) talk to each other.
ESPHome is the transport, as for NSPanel Easy: the panel fires Home Assistant events, and the integration calls
the panel's ESPHome actions. There is no other connection.

The panel only draws. What a slot shows and what a tap does is decided by the integration.

## Screen model

| Page | What it holds |
| --- | --- |
| `home` (0) | Room name, page dots, **7 chips** (status icons), a Bluetooth icon while the Bluetooth proxy works, and Wi-Fi in the top bar; clock, date, weather icon, outdoor temperature and a status line; 5 tiles for the indoor temperature and **5 values** (name and text); a button for the QR code page on the sixth place; a line at the bottom for each hardware button that is on |
| `grid` (1) | A title and **6 tiles** (icon, name, second line). Shown for grid page 1 to 4, and for the 7 slots of page 0 right after home. Slots 7 and 8 come on a second part of the page |
| `notify` (2) | A message (ADR 0063, firmware 1.0.4; the countdown 1.0.6): a ring with an icon in the colour of its level, the level, the time it came, title, text, the time left as a countdown and a bar, OK and an optional action button |
| `entities` (4) | Entity pages 1-4: a title and **8 entities** (icon, name, value) in 2 columns. The page ring runs through home, its buttons, the grid pages, the entity pages, utilities, timer, stopwatch, alarm clocks, media, alarm and QR code, as far as they are in use |
| `weather` (5) | The weather now (icon, state, source, temperature, high and low of today) above **5 days**: day, icon, high, low and one extra line (e.g. rain). The icons are in colour (firmware 1.0.2, ADR 0061). Opened by tapping the weather on home once day 1 is set; not in the page ring since 1.0.3 (ADR 0062): a swipe to the side goes home |
| `clock` (6) | Screensaver (ADR 0055): a large clock that moves every minute, with the date and the weather or on a background picture; also shown asleep and while cleaning. Any touch opens the wake-up page |
| `details` (7) | Details of one entity: title, icon, state, an info line and up to **6 control buttons** defined by the integration; back returns to the page it came from |
| `qrcode` (8) | A title, a QR code (up to 200 characters, black on white) and a line of text; the last page of the page ring, unless `qrcode_button` is on: then only the button opens it (0.13.9) |
| `utilities` (9) | Energy dashboard: a title and **8 groups** (grid, 6 groups, home), each with an icon, a label, two values and a flow arrow (in or out); in the page ring before the QR code page |
| `graph` (10) | The last 24 hours of a home value: a line of **288 points** (one per 5 minutes), the value now, highest, lowest and mean; back returns to the page it came from |
| `timer` (11) | Kitchen timer: hours, minutes and seconds left as wheels that turn with the finger, start/pause and reset. Reset, or a touch while it rings, brings back the time it was started with; reset at rest clears it. While it is open the left hardware button adds an hour and the right one a minute. Runs on the panel, the buzzer rings at zero; in the page ring when enabled |
| `stopwatch` (17) | Stopwatch: time with hundredths of a second and state, start/stop and reset, also with the right and left hardware button; runs on the panel; in the page ring when enabled |
| `wakeups` (18) | The room's alarm clocks (ADR 0045): **3 a page**, at most 9, each with time, name, a line of text and on/off, and a button for a new one; in the page ring when enabled |
| `wakeup` (19) | One alarm clock: time (wheels and hardware buttons, as on the timer page), on, once, days, buttons for light, music and curtains, cancel and save |
| `wakeup_opt` (20) | The light, music or curtains of that clock: up to **6 rows** (label and value) from the integration, and back |
| `alarm` (12) | Alarm (ADR 0053): an icon in a ring in the state's colour, the state, a line of text, and a bar with up to **4 modes**, each with an icon and a label, the one that is on lit; in the page ring while defined, unless `alarm_button` is on |
| `alarm_code` (23) | The keypad for the code of the mode that is tapped, with a dot for each digit; only when a code is needed. Reports page event 35, as `alarm`. It closes when the alarm's state changes after the check (firmware 0.13.22) |
| `countdown` (13) | A full-screen countdown (e.g. the exit delay): title, seconds, a line of text, *Use panel* (hides it; the countdown runs on in the status line on home) and *Disarm* (opens the alarm page) |
| `thermostat` (14) | Climate: the target on an arc with -/+, the temperature now, up to **4 modes** and 3 rows of facts. Not in the page ring since 0.13.6: swiping down opens it, for the climate entity that `climate` set without `show`, else for the thermostat on the panel. Also opened from a tile (`climate` with `show`) |
| `media` (16) | A media player: source, track, artist, progress, previous, play/pause, next and volume. In the ring, or opened from a tile (`media` action) |
| `diag` (15) | Diagnostics: 14 facts (firmware, ESPHome, API, config version, IP, Wi-Fi, MAC, uptime, heap, PSRAM, start reason, HA connection, display restarts, temperature). Opened by holding the clock on home |
| `cover` (22) | A curtain, screen or awning: a window with the fabric at its position, on which the finger moves it, the percentage, a line of text and open, stop and close. Not in the page ring: only opened with `cover` (firmware 0.13.15, ADR 0052) |
| `settings` (21) | The running firmware version and the panel's own settings: brightness (awake, dimmed, asleep), dim, home and sleep times, the page after sleep and the notification sound. Opened by moving a finger up; it sets the entities of the same name |
| `boot` (3) | Start-up screen (mockup 11): progress of 6 start-up steps, 9 device facts and the last 14 log lines. Shown from power-on until `config_done`; without Home Assistant 30 s with a kept configuration, else 90 s |

A **slot** is a tile with an icon and a label. The firmware keeps every slot in memory (7 on page 0, 4 x 8 on the
grid) and draws the ones on the page that is shown. A slot with an empty icon and label is hidden.

Slot addresses: `page` 0 = the buttons page after home (slots 1-7), `page` 1-4 = grid page 1-4 (slots 1-8).

Icons are MDI glyphs from the NSPanel Easy icon font: the integration sends the glyph itself, codepoint
U+E000 + the icon's position in `data/icon_names.txt` of NSPanel Easy (also in the integration, `custom_components/nspanel_easy/data/`). Colours are RGB565 numbers, as in NSPanel Easy.

## Events: panel to Home Assistant

Every event is `esphome.nspanel_custom` with these fields, plus the fields of its `type`:

| Field | Value |
| --- | --- |
| `device_name` | The ESPHome node name, e.g. `nspanel-woonkamer` |
| `type` | See below |
| `api_version` | `"1"` |
| `firmware_version` | e.g. `"0.9.0"` |

| `type` | Extra fields | When |
| --- | --- | --- |
| `boot` | `tft_version` (empty when unknown) | The panel and its display have started. The integration sends the whole configuration. |
| `config_request` | `tft_version` (empty when unknown) | The panel wants the whole configuration: every time Home Assistant connects (also when it had one, ADR 0047), 20 s after `boot` without `config_done`, or after a `resync`. |
| `tap` | `page` (0-4, 11-14 for an entity page, or 40 for a value on home), `slot` (1-8; 1-5 for a value), `action` (`short` or `long`, long = held 0.8 s or more) | A slot, an entity or a home value is tapped. |
| `dim` | `page` (0-4), `slot` (1-8), `value` (1-100) | A finger slides on a tile with `slot_dim`: the brightness it chose, at most every 250 ms, and the last one when it stops. Sliding never turns a light off; sliding up turns on one that is off. The tile shows this value until 2.5 s after the last step. |
| `cover` | `page` (0-4), `slot` (1-8), `value` (0-100, 100 = open) | A finger slid on a tile with `slot_cover`: the position it chose, once, when the finger has rested 0.6 s. The tile shows this value until 2.5 s after the last step. |
| `hw_button` | `button` (`left` or `right`), `action` (`short`, `long` or `hold`) | A hardware button is pressed. `short` and `long` come on release; `hold` (firmware 1.0.1) comes once after 0.8 s, while the button is still held, and `long` still follows. No `hold` on the timer, stopwatch and alarm clock pages, over a message or countdown, or with the child lock or cleaning mode on. On a page with `details_dim` the buttons dim and send no `hw_button`. Sent also when the button switches its relay itself, but not while the timer, the stopwatch or one alarm clock is open: there the buttons set the time (ADR 0044). |
| `page` | `page` (0 home, 1-4 grid page, 7 the buttons of page 0, 8 boot screen, 9 notification, 11-14 entity page 1-4, 20 weather, 21 clock, 30 details, 31 QR code, 32 utilities, 33 graph, 34 timer, 35 alarm, 36 countdown, 37 thermostat or climate, 38 diagnostics, 39 media, 41 stopwatch, 42 alarm clocks, 43 one alarm clock, 44 its options, 45 settings, 46 curtain or screen) | The page shown changes. |
| `detail` | `key`, `index` (1-6), `action` (`short` or `long`), `value` | A control button on the details page is tapped; `key` is the one given in `details_show`. Also on the climate page (`key` of `climate`; `index` 3-6 = mode 1-4) and the media page (`key` of `media`; 1 previous, 2 play/pause, 3 next). With `action` `set` and `index` 0, `value` is the target chosen on the climate page (sent once the user stops tapping), the volume 0-100, or the value 0-100 of `details_slider` on the details page. On the cover page (`key` of `cover`) `index` is 1 open, 2 stop, 3 close, also for an awning; with `set` and 0, `value` is the position (0-100, steps of 5) on which the finger left the window. |
| `timer` | `state` (`started`, `paused`, `changed`, `reset` or `finished`), `seconds` (left) | The kitchen timer changes; `changed` is a time set on the panel. `reset` also follows a touch that silences it; its `seconds` are the time ready to start again (always 0 before firmware 1.0.5). |
| `stopwatch` | `state` (`started`, `stopped` or `reset`), `seconds` (measured) | The stopwatch starts, stops or goes back to zero. |
| `wakeup` | `action`, `index`, `step`, `clock_id`, `clock_time` (`HH:MM`), `days`, `once`, `enabled` | Something is done with an alarm clock; see [Alarm clocks](#alarm-clocks). |
| `alarm` | `mode` (the key of the mode button), `code` (digits typed, may be empty) | A mode is chosen on the alarm page, with the code when one is needed. Home Assistant checks the code; the panel forgets it at once. When it is refused, answer with `alarm_info` and an `error`. |
| `notify_closed` | `reason` (`ok`, `action`, `timeout` or `cleared`), `notify_id` | A message closes; `action` = its second button. |

## Actions: Home Assistant to panel

Each is an ESPHome action: `esphome.<node name with _>_<action>`, e.g. `esphome.nspanel_woonkamer_slot`.

| Action | Fields | What it does |
| --- | --- | --- |
| `slot` | `page` int, `slot` int, `icon` string, `label` string, `state` int, `color_on` int, `color_off` int | Sets one slot. `state`: 1 on, 0 off, -1 unavailable (dimmed). The icon has `color_on` when on, else `color_off`. |
| `slot_relay` | `page` int, `slot` int, `relay` int (1, 2 or 0) | The relay of this panel that the slot switches, 0 = none. Without Home Assistant such a tile keeps its colour and switches the relay itself; with it a tap is a `tap` event as always. Kept until changed, so send 0 too. |
| `slot_dim` | `page` int, `slot` int, `brightness` int | The brightness of the slot's light, 0-100, 0 = off (firmware 0.13.11, ADR 0050). A finger moving up or down on the tile then dims it (`dim` event). -1: it does not dim, and up and down open the settings and the thermostat, as elsewhere. Send it for every slot, and when the brightness changes. From firmware 0.13.13 a tile that is on shows 1-100 as a bar from its bottom edge (ADR 0051). |
| `slot_cover` | `page` int, `slot` int, `position` int, `style` string, `slide` bool | The curtain or screen of a slot (firmware 0.13.15, ADR 0052). `position` as in Home Assistant, 0-100, 100 = open: the tile shows the covered part in grey, from its top edge, or from both sides for a `curtain`. -1: not a cover, or its position is not known. `style`: `screen` (also blinds and shutters), `curtain`, or `awning` (100 = out, so it covers then). With `slide` a finger moving up or down sets the position (`cover` event). Send it for every slot, and when the position changes; a slot has either this or `slot_dim`, the other is -1. |
| `slot_state` | `page` int, `slot` int, `state` int | Changes only the state of a slot, for state changes of its entity. |
| `slot_info` | `page` int, `slot` int, `info` string, `centered` bool | The second line of a slot (e.g. "On · 80%"), and whether its icon and name stand in the middle (scenes). |
| `grid_page` | `page` int (1-4), `title` string | Sets a grid page's title. |
| `grid_pages` | `count` int (0-4) | How many grid pages are used. 0 takes them out of the page ring. |
| `home_text` | `field` string, `value` string | `field`: `temp_out`, `temp_in`, `status`, `room` (top bar) or `weather_icon` (a glyph). An empty `temp_in` shows the panel's own sensor. A space hides it. |
| `home_value` | `index` int (1-5, 5 from firmware 1.0.1), `icon` string, `value` string, `color` int | One of the 5 values on home, a formatted value. Empty hides it. Without `home_places` the indoor temperature and the values in use fill the tiles in order, and what is left after 5 tiles is not shown. `icon` and `color` are not shown since 0.12.0. |
| `home_value_label` | `index` int (1-5), `label` string, `color` int | The name above a value, and the colour of the value (-1 = the text colour). |
| `home_places` | `v1`..`v5` int | What each tile on home shows (firmware 1.0.1, ADR 0059): -1 nothing, 0 the indoor temperature, 1-5 a value. `v1`-`v3` are the lower row from the left, `v4` and `v5` the upper row. A tile whose item is empty or hidden stays empty; nothing moves up. Send it before `config_done`; kept over restarts. |
| `chip` | `index` int (1-7), `icon` string, `color` int | One of the 7 status icons in the top bar. An empty icon hides it. |
| `hw_bar` | `side` string (`left`/`right`), `state` int | The bar of a hardware button: -1 hidden, 0 off, 1 on (accent colour). Until this is sent, a bar follows its relay. |
| `entity_pages` | `count` int (0-4) | How many entity pages are used. |
| `entity_page` | `page` int (1-4), `title` string | Title of an entity page. |
| `entity_row` | `page` int, `row` int (1-8), `icon` string, `name` string, `value` string, `color` int | One entity: glyph in `color`, name and formatted value. All empty hides it. |
| `weather_day` | `day` int (1-5), `name` string, `icon` string, `high` string, `low` string, `extra` string | One day of the weather page, texts formatted by the integration. An empty `name` for day 1 means that there is no forecast: a tap on the weather or the wake-up page *Weather* does not open it (firmware 1.0.1). |
| `weather_now` | `icon` string, `state` string, `source` string, `temp` string, `range` string | The upper part of the weather page (firmware 1.0.2, ADR 0061), texts formatted by the integration, e.g. the glyph of `mdi:weather-cloudy`, `Cloudy`, `KNMI`, `12.2 °C` and `11° / 10°`. `state` has 186 pixels (about 20 letters), `temp` 132 (`-12.2 °C`). An empty field shows nothing. All empty, or never sent: the icon and temperature of home and the high and low of day 1. Send it before `config_done` and when something changes. The panel gives the icons of a weather condition their colours; another icon has the accent colour. |
| `screensaver` | `idle_s` int | Sets the entity "Timeout screensaver": the screensaver after this many seconds without a touch; 0 = off. Only another value than the last one sent counts. |
| `details_show` | `key` string, `title` string, `icon` string, `color` int, `state` string, `info` string | Opens the details page (or refreshes it) and clears its buttons. `key` names what is shown, usually the entity id. |
| `details_update` | `key` string, `icon` string, `color` int, `state` string, `info` string | New state while the page shows `key`. |
| `details_button` | `key` string, `index` int (1-6), `icon` string, `label` string, `active` bool | One control button; `active` shows it in the accent colour. Empty icon and label hide it. |
| `details_slider` | `key` string, `label` string, `value` int | A bar of 0-100 under the buttons, such as the speed of a fan (firmware 0.13.17, ADR 0054); -1 = none. `details_show` takes it away, so send it after that, and again when the value changes. A touch sends a `detail` event with `index` 0, `action` `set` and `value` 0-100 in steps of 5. |
| `details_dim` | `key` string, `idle_s` int (0-3600) | The hardware buttons change the slider of the details page: left lowers, right raises; see [Dim with the hardware buttons](#dim-with-the-hardware-buttons) (firmware 1.0.1, ADR 0060). Send it after `details_slider`, once each time the page opens; `details_show` ends it. It does nothing while the slider is -1. After `idle_s` without a touch or a button the panel goes home; 0 = as set in "Back to home after". |
| `qrcode` | `title` string, `value` string, `message` string | The QR code page. An empty `value` takes the page out of the ring. |
| `qrcode_button` | `enabled` bool, `icon` string, `color` int, `label` string | A button on home that opens the QR code page (firmware 0.13.5, ADR 0049); the `page` event (31) follows, no `tap`. It shows only while `qrcode` has a `value`, and takes the page out of the page ring (0.13.9). An empty `icon` is the icon of a QR code; `color` is for the icon, -1 = the theme's text colour. `label` has 90 pixels (10 to 11 letters), a longer one is cut with "…"; with `alarm_button` too there is only the icon (0.13.22). |
| `utilities` | `enabled` bool, `title` string | The utilities page: `enabled` puts it in the page ring. |
| `utility` | `index` int (1-8), `icon` string, `color` int, `label` string, `value1` string, `value2` string, `flow` int | One group of the utilities page. `flow`: 1 flowing in, -1 flowing out, 0 none (no arrow). All texts empty hide it. |
| `graph` | `title` string, `icon` string, `color` int, `now` string, `high` string, `low` string, `mean` string, `points` string | Opens the graph page (or refreshes it). `points`: up to 288 numbers 0-255, comma separated, oldest first; 0 is the bottom of the graph, 255 the top. The integration scales the values and fills gaps. |
| `graph_key` | `key` string | Optional, right after `graph`: the entity of the graph, for the sensor *Detailed entity*. |
| `graph_now` | `now` string | The value now, while the graph page is open. |
| `settings` | `time_format` string, `date_format` string, `language` string, `sleep_s` int, `brightness` int, `relay1_local` bool, `relay2_local` bool, `home_after_s` int, `decimal_separator` string, `temp_decimals` int, `temp_unit` string, `unit_space` bool | `strftime` formats; `language` `nl` or `en` for day and month names (`%A %a %B %b`); `sleep_s` 0 = screen never off; `brightness` 1-100; `relayN_local`: the hardware button switches its relay itself; `home_after_s`: back from the grid to home after this many seconds without a touch (0 = never). `sleep_s`, `brightness` and `home_after_s` are entities too: a value goes to the entity only when it differs from the last one sent (firmware ADR 0043). |
| `relay_fallback` | `relay1` bool, `relay2` bool | For a button with `relayN_local` off (firmware 1.0.1, ADR 0058): while the panel is offline, a short press switches relay 1 (left) or 2 (right), and no `hw_button` event is sent for it. Offline also means after a return until `config_done`. A long press never switches, nor does the button of the thermostat's relay. Send it before `config_done`; kept over restarts. Default: both off. |
| `night` | `brightness` int, `from_min` int, `to_min` int | Night brightness (1-100) between `from_min` and `to_min`, minutes after midnight (may run over midnight; equal = no night). The panel switches between `brightness` from `settings` and this by itself every minute, also without Home Assistant. |
| `night_now` | `enabled` bool | Keeps the screen at "Display brightness dimmed", also when touched, e.g. while the alarm is armed; a message is not dimmed; off = dimmed only without a touch. Not kept over a restart. Use this instead of another `brightness` in `settings`, which changes the entity "Display brightness". |
| `cleaning` | `seconds` int (1-600) | Cleaning mode: touch is off for this long; the clock page shows the seconds left, then home. Also a button entity "Cleaning mode" (30 s). |
| `child_lock` | `locked` bool | Touch off (`true`) or on again. The hardware buttons keep working. Also a switch entity "Child lock", kept over restarts. Holding the left hardware button 5 s unlocks it (and ends cleaning mode). |
| `timer_page` | `enabled` bool | Puts the kitchen timer page in the page ring. |
| `stopwatch_page` | `enabled` bool | Puts the stopwatch page in the page ring. |
| `wakeups` | `enabled` bool, `count` int (0-9), `options` int | The alarm clocks page: `enabled` puts it in the page ring. Send it before the clocks. `options` is what a clock has besides its time: 1 light + 2 music + 4 curtains. |
| `wakeup` | `index` int (1-`count`), `clock_id` string, `clock_time` string, `days` string, `once` bool, `enabled` bool, `name` string, `info` string | One alarm clock. `clock_time` is `HH:MM` in 24 hours, `days` the days as digits, 0 = Monday (`01234` = working days). `info` is the line under the name, e.g. the days. |
| `wakeup_options` | `title` string, `label1`, `value1`..`label6`, `value6` string, `active` int | Opens the options of the clock that is open, or refreshes them. An empty label hides a row. `active`: the rows shown in the accent colour, 1 for row 1, 2 for row 2, 4 for row 3, and so on. Ignored when the user has left the clock. |
| `timer_start` | `seconds` int | Starts the kitchen timer. |
| `timer_stop` | none | Stops the kitchen timer, also while it rings. Its page shows the time it was started with, ready to start again (before firmware 1.0.5: zero). |
| `alarm` | `title` string, `state` string, `color` int, `code_required` bool, `mode1`..`mode4` string, `key1`..`key4` string | Defines the alarm page: its state in `color`, and up to 4 modes (label and key; an empty key hides the mode, no modes hides the bar). From firmware 0.13.22 send every mode, also `disarm` and the one that is on. The panel gives `disarm`, `arm_away`, `arm_home`, `arm_night` and `arm_vacation` their icon, other keys a shield. With `code_required` a mode opens the keypad first; the check also sends without digits. Sent again when the alarm's state changes. |
| `alarm_info` | `icon` string, `info` string, `active` string, `ok` string, `error` string | More for the alarm page (firmware 0.13.16, ADR 0053); send it after every `alarm`. `icon` stands in the ring, empty = a shield. `info` is the line under the state, e.g. "Since 08:12". `active` is the key of the mode that is on: it is lit in the state's colour, and a tap on it does nothing; empty = none. `ok` is the mode that is wanted at once, `disarm` while the alarm is pending or triggered, else empty: `alarm_open` and the countdown's *Disarm* then open its keypad, and without a code *Disarm* sends it immediately (0.13.22). `error`, e.g. "Wrong code", takes the place of `info`, in red, until a key is tapped or the page closes; send it when a mode is refused. Every string may be empty. |
| `alarm_button` | `enabled` bool, `icon` string, `color` int, `label` string | Send it after `alarm`, before `config_done`. A button on home that opens the alarm page (firmware 0.13.22, ADR 0056); the `page` event (35) follows, no `tap`. It shows only while there is an `alarm`, and takes the page out of the page ring. An empty `icon` is the one of `alarm_info`, else a shield; `color` -1 is the colour of the alarm's state, so the button follows the alarm by itself. With `qrcode_button` too, both are an icon in half the place, without a name; alone it shows `label`, as `qrcode_button` does. |
| `alarm_open` | none | Opens the alarm page and wakes the screen. May be sent again, e.g. after a reconnect: digits being typed on the open page stay. |
| `countdown` | `title` string, `seconds` int (1-3600), `message` string | Opens the countdown page; the panel counts down by itself and returns to the page it came from at zero. Sent again with the same `title`, e.g. after a reconnect, it only corrects the seconds when the user has hidden it (0.13.16). |
| `countdown_cancel` | none | Ends the countdown (e.g. the alarm was disarmed). |
| `thermostat` | `relay` int (0, 1 or 2) | The relay the thermostat on the panel switches; 0 turns it off. Kept over restarts. The hardware button of that relay no longer toggles it. With the substitution `thermostat_internal: "false"` the thermostat is also a `climate` entity. |
| `climate` | `key` string, `title` string, `target` float, `low` float, `high` float, `step` float, `current` string, `mode1`..`mode4` string, `active` int, `label1`, `value1`..`label3`, `value3` string, `show` bool | The climate page of an entity. `low`-`high` is the range of the arc (equal = no target), `current` a formatted temperature, `active` the mode that is on (1-4, 0 = none). `show` opens the page; without it the data is for the page that swiping down opens, or for the opened page with this `key`. An empty `key` removes it. |
| `media` | `key` string, `title` string, `source` string, `track` string, `artist` string, `playing` bool, `position` int, `duration` int, `volume` int, `show` bool | The media page. `position` and `duration` in seconds (0 = no progress bar); the panel counts on while it plays. `volume` 0-100, -1 = none. `key` and `show` as for `climate`. |
| `cover` | `key` string, `title` string, `state` string, `position` int, `style` string, `slide` bool, `buttons` int, `active` int, `show` bool | The page of a curtain, screen or awning (firmware 0.13.15, ADR 0052). `state` is a line of text, e.g. "Closing". `position` 0-100, 100 = open, -1 = not known (an empty, grey window, whatever `state` says); the panel writes the percentage itself. `style` as for `slot_cover`. `slide`: the finger on the window sets the position. `buttons` is what it can do: 1 open + 2 stop + 4 close. `active` lights a button while it moves: 1 opening, 3 closing, 0 none. `show` opens the page; without it the call only changes the page when it holds this `key`. The panel labels the buttons in its language. |
| `calibration` | `offset` float (-10 to 10) | Added to the panel's temperature sensor; also a number entity "Temperature offset", which takes the value only when it differs from the last one sent. |
| `theme` | `name` string, `background` int, `tile` int, `nav` int, `text_color` int, `muted` int, `accent` int, `tile_pressed` int | The colours of every page (RGB565), and the theme's name (shown in `text_sensor` "Theme"). The panel repaints at once. The integration has ready-made themes by name (dark, and light ones for the white panel). The names `canal-houses`, `polder`, `horizon`, `dunes` and `contours` also show the background picture of that name on home and the button pages (firmware 0.13.2, ADR 0048; `backgrounds` in `layout/layout.json`); every other name shows none. |
| `config_done` | `version` string | The integration has sent everything. The panel stops asking and remembers `version` (in `text_sensor` "Config version"). |
| `notify` | `title` string, `message` string, `timeout_s` int, `level` string, `notify_id` string, `beep` bool, `priority` int, `action` string | Adds a message. Messages wait in a queue of 8: the highest `priority` is shown first, equal ones oldest first; a message with the same `notify_id` replaces the earlier one. The top of the page shows "1/3" while more wait. `level` gives the icon and the colour: `info` (blue), `warning` and `doorbell` (accent; the doorbell has a chime) or `alarm` (red); with `beep` each level has its own sound. `action` labels a second button (e.g. *Open door*); empty hides it. It closes by itself after `timeout_s` seconds from when it is shown (0 = stays until a button or `notify_clear`), then the next one shows, else the panel goes back to the page it came from. The screen wakes up. |
| `notify_clear` | none | Closes all messages; each is reported as `cleared`. |
| `notification_show`, `notification_clear` | as NSPanel Easy | Kept so tools that message NSPanel Easy panels (e.g. RoomControl) work unchanged: an `info` message of priority 0 that stays until OK or `notification_clear`. There is one: a new one replaces it, and `notification_clear` closes only this one. Its `notify_id` in `notify_closed` is `notification_show`. |
| `show_page` | `page` int (0 = home, 1-4 = grid page) | Goes to a page. |
| `upload_tft` | `url` string | Puts a new TFT file on the display; an empty `url` uses the panel's `tft_url`. The panel restarts the display afterwards and fires `boot` again. |
| `resync` | none | Forgets the configuration and fires `config_request`. |
| `wake` | none | Wakes the screen, e.g. on motion in the room. |
| `beep` | `melody` string (RTTTL) | Plays an RTTTL melody on the buzzer. |

Event fields arrive in Home Assistant as strings (ESPHome sends them so): `page` "2", not 2.

## Alarm clocks

The panel shows the clocks of `wakeups` and `wakeup`, and keeps none itself (ADR 0045). Every `wakeup` event carries the
clock it is about as it is on the panel at that moment: `clock_id` (empty for a new clock), `clock_time`, `days`,
`once` and `enabled` (`true` or `false`).

| `action` | When | What the integration does |
| --- | --- | --- |
| `edit` | A clock is opened, or a new one is started | Takes the light, music and curtains of the clock (or of a new one) as the start of the changes, and drops earlier ones that were not saved |
| `light`, `music`, `covers` | One of these buttons is tapped | Answers with `wakeup_options` |
| `option` | A row of the options is tapped; `index` is 1-6, `step` is `1` for a tap and `-1` for a long press (0.8 s), e.g. a lower volume | Changes that option, not saved yet, and answers with `wakeup_options` |
| `save` | *Save* is tapped; the panel is already back on the list | Saves the clock with its options, then sends `wakeups` and `wakeup` again. When that fails: `notify`, and the clocks again |
| `enabled` | The switch in the list is tapped; the panel shows it already | Switches the clock, and sends it again when that fails |

There is no event for *Cancel*. Without Home Assistant no event is sent, and *Save* leaves the clock open.

## Entities

Besides the API, the panel has ordinary ESPHome entities. The integration uses some of them; all work in Home
Assistant on their own.

| Entity | Type | What |
| --- | --- | --- |
| Relay 1, Relay 2 | switch | The two relays |
| Child lock | switch | Touch off; kept over restarts (see `child_lock`) |
| Display power | switch | Power of the display |
| Automatic TFT update | switch | On by default: about a minute after the start the panel uploads `tft_url` when the TFT is not of the firmware's version, at most 2 times per firmware version (substitutions `tft_auto_update_delay`, `tft_auto_update_tries`) |
| Thermostat | climate | Only with the substitution `thermostat_internal: "false"` (since 1.0.8): the thermostat on the panel, on the relay chosen with `thermostat`. Not the climate entity chosen in the integration |
| Temperature | sensor | The panel's NTC sensor, minus the self-heating, plus the offset |
| Temperature offset | number | -10 to 10 (see `calibration`); for what is left, e.g. a cold outside wall |
| Self-heating | number | 0 to 10: how much the warm panel warms its own sensor. Measured by the panel or set by hand; 0 makes the next measurement count in full |
| Measure self-heating | switch | On by default: measures in the first hour after more than an hour without power (substitutions `self_heating_warmup_min`, `self_heating_off_min`) |
| Current page | text_sensor | Name of the page on the display, e.g. `home`, `grid`, `clock`; `sleep` while the display is off |
| Detailed entity | text_sensor | The entity (`key`) of the open details, graph (with `graph_key`), climate, media or cover page; empty on other pages |
| Notification unread | binary_sensor | On while a message waits for an answer on the panel |
| Notification sound | switch | Off: messages make no sound, whatever `beep` says. The kitchen timer still rings |
| Display | light | The backlight now: off while the display is off, else its brightness (awake, dimmed, night or asleep with the clock). Turning it off puts the display to sleep until a touch, a message or turning it on; another brightness sets "Display brightness". For the power use see [install.md](install.md#power-use-with-powercalc) |
| Display brightness | number | 1-100 %, by day (`brightness` of `settings`) |
| Display brightness dimmed, Timeout dimming | number | Brightness after that many seconds without a touch; 0 s = never |
| Display brightness sleep, Timeout sleep | number | After that many seconds: 0 % = display off, else the clock page at that brightness; 0 s = never |
| Timeout page | number | Back to home after that many seconds without a touch; 0 = never (`home_after_s`) |
| Timeout screensaver | number | The screensaver after that many seconds without a touch; 0 = never (`idle_s` of `screensaver`). Shorter than Timeout sleep, or the display is off first |
| Screensaver | select | Clock, Clock and weather, Pictures (all in turn), or one picture: Canal houses, Polder, Horizon, Dunes, Contours |
| Screensaver picture time | number | With Pictures: the next one after so many minutes |
| Wake-up page | select | The page after sleep and after the screensaver; home when that page is not in use |
| Heap free, Heap max block, PSRAM free | sensor | Memory of the ESP32 |
| Left button, Right button | binary_sensor | The hardware buttons |
| Device name, Theme, Config version, API version | text_sensor | The integration finds the panel's action prefix by Device name |
| Firmware version, TFT version | text_sensor | The TFT version is read from the display; unknown with a TFT older than 0.10.0. When they differ, the panel uploads the TFT by itself (see Automatic TFT update) |
| Cleaning mode, Upload TFT, Restart | button | Cleaning mode for 30 s, the display file from `tft_url`, a restart |
| Factory reset | button | Disabled by default. Forgets all settings kept on the panel, also a Wi-Fi network set up on the panel |

## Examples

Calls from a Home Assistant script or automation, for a panel with node name `nspanel-woonkamer`. With the
integration you rarely need them: it sends all of this from the profile. They help when testing a panel.

Set the first slot on home to a light that is on, in amber:

```yaml
action: esphome.nspanel_woonkamer_slot
data:
  page: 0
  slot: 1
  icon: "\ue334"   # mdi:lightbulb: U+E000 + its index (820) in icon_names.txt
  label: Ceiling
  state: 1
  color_on: 64960   # amber, RGB565
  color_off: 33808
```

Show a doorbell message with an action button, for 30 seconds:

```yaml
action: esphome.nspanel_woonkamer_notify
data:
  title: Doorbell
  message: Someone is at the front door
  timeout_s: 30
  level: doorbell
  notify_id: doorbell
  beep: true
  priority: 70
  action: Open door
```

The answer comes as an event; open the door when the action button was pressed:

```yaml
triggers:
  - trigger: event
    event_type: esphome.nspanel_custom
    event_data:
      device_name: nspanel-woonkamer
      type: notify_closed
      reason: action
      notify_id: doorbell
actions:
  - action: lock.unlock
    target:
      entity_id: lock.front_door
```

With the integration, use its `nspanel_easy.notify` action instead: it reaches one, several or all panels and
fires `nspanel_easy_message_closed`.

Start the kitchen timer for 10 minutes, and arm the alarm with a 30 s exit delay on the screen:

```yaml
- action: esphome.nspanel_woonkamer_timer_start
  data:
    seconds: 600
- action: esphome.nspanel_woonkamer_countdown
  data:
    title: Arming
    seconds: 30
    message: Leave the house now
```

A tap on home slot 3, as it arrives in Home Assistant:

```yaml
event_type: esphome.nspanel_custom
data:
  device_name: nspanel-woonkamer
  api_version: "1"
  firmware_version: "0.9.0"
  type: tap
  page: "0"
  slot: "3"
  action: short
```

## Updates (OTA)

The integration updates panels one by one or all at once, in two parts:

- **Firmware:** through the ESPHome dashboard, as the integration already does for NSPanel Easy (build, then install over the air).
- **Display (TFT):** by the panel itself after a firmware update (switch *Automatic TFT update*), or with the
  `upload_tft` action. Upload the TFT after the firmware, one panel at a time: an
  upload takes a few minutes and the display is blank meanwhile.

## Dim with the hardware buttons

From firmware 1.0.1 (ADR 0060). A light that can dim answers a `hold` with `details_show`, `details_button` for each button,
`details_slider` with the brightness (0 = off) and `details_dim`. After that:

- Send a changed brightness with `details_slider`, and the rest with `details_update`. Not with `details_show`: that ends the dimming.
- Leave the percentage out of `state` and `info`. The slider runs ahead of Home Assistant, so the two would differ.
- While the page is open the buttons send no `hw_button` and switch no relay. The release of the press that opened it does
  send `long`: ignore a `long` whose `hold` was used.
- A press goes to the next multiple of 10 at once, holding goes on by 5 every 250 ms, from 1 to 100. The buttons never turn a light off.
- Each value comes as a `detail` event with `index` 0 and `action` `set`, at most every 250 ms, and always the last one. The slider
  keeps it until 2.5 s after the last step, and then shows the last `details_slider`.
- When Home Assistant goes away the panel goes home, and does not open the page again by itself.

## Order at start

1. The panel starts and fires `boot`. When Home Assistant connects later than that, it gets a `config_request` instead.
2. The integration sends `settings`, `theme`, `grid_pages`, `grid_page` per page, `slot` per slot, the home page
   (`home_text`, `home_value`, `home_places`, `chip`, `hw_bar`), `entity_pages` with `entity_page` and `entity_row`, `weather_day`, `weather_now`,
   `screensaver`, `qrcode`, `utilities` with `utility`, `relay_fallback`, `night`, `timer_page`, `wakeups` with `wakeup`, `thermostat`, `calibration` and
   `alarm`, each only when it is in use, then `config_done`.
3. Without `config_done` within 20 s the panel fires `config_request`, and does that again every 60 s.

A changed profile only needs the changed actions and a new `config_done`.

## Without Home Assistant

While Home Assistant is away, what needs it is grey and a tap on it sends nothing (ADR 0047). The panel keeps the last
settings, theme, room name, slots, `home_places` and `relay_fallback` in flash, but no values. After a return it fires `config_request` and stays grey until
`config_done`: answer with everything, values included. Sending it all again leaves the open page and a message as they are;
only a page that no longer exists goes home. Events of the time in between are not sent later, such as `notify_closed` and
`timer`. An open details, graph or cover page is not asked for: send it again when the panel's sensor *Detailed entity* names one.

## Versions

This document describes API version 1, as in firmware release
[v0.9.0](https://github.com/wizzard722/nspanel-custom-firmware/releases/tag/v0.9.0) and later 0.x releases.
`api_version` goes up by one for a change that breaks the integration. Adding an action or an event field does
not count as one. The integration refuses a panel whose `api_version` it does not know, and says so in Repairs.

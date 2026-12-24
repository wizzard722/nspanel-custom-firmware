# 0047. Keep working without Home Assistant

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0023](0023-robust-boot-and-connection.md); changes the reboot of [ADR 0024](0024-live-configuration.md)
  and "the configuration lives in memory only" of [ADR 0007](0007-panel-asks-for-config.md)

## Context

Paul: when Home Assistant is offline for a while, the panel must simply keep working. What needs Home Assistant is to be
greyed out. Until now the panel showed old values as if they were new, a tap did nothing without a word, a restart
without Home Assistant left an empty panel, and 15 minutes without Wi-Fi restarted it, also in the middle of a timer.

## Decision

- **Grey is what does not work now.** While Home Assistant is away, everything that needs it is grey: tiles, entity rows,
  buttons on details, climate, media and alarm, the second button of a message, and values that no longer follow. Swiping,
  clock, timer, stopwatch, settings, the thermostat on the panel and both relays look and work as always.
- **A tap on something grey says why:** for 3 seconds the title reads "HA offline · 21:48", the time it went away. Nothing
  is sent, also not later. The status line on home shows the same for as long as it lasts.
- **A tile for a relay of the panel keeps working**, when the integration says which one it is (new action `slot_relay`).
  A tap then switches the relay as the hardware button does; not the relay the thermostat uses.
- **The last configuration is kept** in flash: settings, theme, room name, buttons, page titles, and whether the timer and
  stopwatch pages are used. After a restart without Home Assistant the panel opens home with these after 30 seconds.
  It is written 10 seconds after `config_done` and only when it changed, to spare the flash. A new firmware version
  starts without it.
- **Not kept:** values, because they would be old, and with them the entity, weather, utilities, climate, media, alarm and
  alarm clock pages. Also not the QR code, which may hold a Wi-Fi password (principle 26).
- **Fresh after every return.** When Home Assistant connects, the panel asks for the whole configuration again and stays
  grey until `config_done`, so grey never turns into an old value. The page that is open stays open.
- **Wi-Fi gone restarts the radio, not the panel**, every 15 minutes. Only after 24 hours, with no timer, stopwatch or
  message in use, the panel restarts. The setup message appears only if it had no Wi-Fi since the start.
- **The time also comes from the internet** (NTP), so the clock is right after a restart without Home Assistant. The time
  zone is remembered.

Not chosen: alarm clocks that ring on the panel itself (two lists that can differ, ADR 0045), and keeping taps to send
later (a light that goes on by itself after an hour).

## Consequences

- A connection that breaks without a goodbye (cable out, power cut) is noticed after up to about 2.5 minutes, the
  keepalive of ESPHome. Until then taps go nowhere.
- RoomControl's alarm clocks do not ring on the panel while Home Assistant is away.
- Without `slot_relay` every tile is grey, also one for a relay; the hardware buttons still switch it.
- Without internet the clock stays empty after a restart, until Home Assistant is back.

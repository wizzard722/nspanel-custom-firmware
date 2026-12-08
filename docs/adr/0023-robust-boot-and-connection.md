# 0023. Boot and connect robustly, keep working without Home Assistant

- Status: Accepted
- Date: 2026-12-08

## Context

A wall panel must always start and always come back: after a power cut, a Wi-Fi outage, a Home Assistant restart
or a bad update, without anyone climbing a ladder with a USB adapter. The display has its own controller and can
hang on its own.

## Decision

- **Power the display first.** Its power pin switches on at boot priority 800, before the UART and the display
  component start.
- **Display watchdog.** If the display has not answered 45 s after boot, the firmware switches its power off and on,
  up to 3 times, and skips this during a TFT upload. Nothing else waits for the display.
- **No reboot when Home Assistant is away** (`api.reboot_timeout: 0s`): relays and hardware buttons keep working,
  and the panel reconnects by itself. On every reconnect without a configuration the panel asks for it at once.
- **Wi-Fi:** no power saving, reboot only after 15 minutes without Wi-Fi, and a fallback hotspot with captive portal
  after 2 minutes to fix the settings.
- **Safe mode** after 5 boots in a row that do not get far: only Wi-Fi and OTA run, so a broken update can always be
  replaced over the air.
- Relays restore their last state after a power cut; hardware buttons switch their relays locally by default.

## Consequences

A panel without Home Assistant behaves like a plain light switch. A display that hangs is recovered without a
visit. A panel stuck in safe mode shows nothing on screen, but is reachable for OTA.

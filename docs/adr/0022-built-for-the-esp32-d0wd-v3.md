# 0022. Built for the ESP32-D0WD-V3, and as little work for it as possible

- Status: Accepted
- Date: 2026-12-08

## Context

The Sonoff NSPanel EU has an ESP32-D0WD-V3 (dual core, chip revision 3), 4 MB Winbond flash, external PSRAM and a
Nextion NX4832F035 display on a UART ([teardown](https://blakadder.com/nspanel-teardown/)). A generic ESP32 build
carries workarounds for older chip revisions and every flash driver, and a naive display driver resends values the
display already shows. Every command costs UART time and CPU.

## Decision

- Build for that chip: `minimum_chip_revision: "3.0"` (drops the workarounds for revisions 0-2, among them the
  PSRAM cache workaround that slows every PSRAM access), `flash_chip: generic` (only the driver the panel needs),
  `flash_size: 4MB`, PSRAM on its own pins (ADR 0012).
- Send only what changed: the firmware remembers per component what it sent (text, colours, visibility). After a
  page load it starts from the page's compiled defaults, generated with the layout (ADR 0004), so a theme equal to
  the compiled one costs no commands at all.
- Let the display and the timers do the work: no polling (`update_interval: never`), the clock redraws once a
  minute, countdowns and timeouts run on the panel instead of with a message per second from Home Assistant.
- Log at `INFO` by default; `DEBUG` only for troubleshooting.

## Consequences

Less UART traffic, less CPU and faster page changes. The firmware does not start on an ESP32 older than revision 3;
every NSPanel EU we know of has a V3. Any code that changes the display must go through the cache helpers
(`text`, `font_color`, `bg_color`, `visible`), or the cache goes stale.

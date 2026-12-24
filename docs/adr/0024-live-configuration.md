# 0024. Change everything live, restart as little as possible

- Status: Accepted
- Date: 2026-12-08

## Context

A restart blanks the screen, drops the relays' Home Assistant link and, for a wall panel, is noticed by everyone in
the room. Many firmwares restart to apply a setting.

## Decision

- Every setting, theme, slot, page title and text is applied live through an action (`settings`, `theme`, `slot`,
  `grid_page`, `home_text`, ...). The firmware stores nothing that needs a restart to take effect.
- A changed profile sends only the changed actions and a new `config_done`; the panel redraws in place.
- A TFT upload restarts only the display, not the ESP32; afterwards the panel asks for its configuration again.
- The ESP32 restarts only for a firmware update (OTA), on the user's request, or as the last resort of a recovery:
  Wi-Fi gone for 24 hours ([ADR 0047](0047-keep-working-without-home-assistant.md)), or a boot loop into safe mode (ADR 0023). It never restarts because Home Assistant is
  away.
- New features must follow this: an option that would need a restart is redesigned to be applied live, or recorded
  in an ADR with the reason.

## Consequences

Profiles and themes can be tried out freely. The firmware keeps its configuration in RAM (PSRAM) and needs the
integration after a restart (ADR 0007), which is rare by design.

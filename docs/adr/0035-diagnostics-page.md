# 0035. A diagnostics page

- Status: Accepted
- Date: 2026-12-08

## Context

Phase 4 asks for diagnostics on the panel: when something is wrong, the facts must be readable at the wall without
a laptop.

## Decision

- A `diag` page with 14 facts in two columns, in the boot screen's monospaced font: firmware, ESPHome and API
  version, config version, IP, Wi-Fi signal, MAC, uptime, free heap and PSRAM, start reason, the Home Assistant
  connection, display restarts and the temperature.
- It is opened by holding the clock on home (0.8 s), so it never gets in the way, and refreshed every 2 seconds
  while it is shown, from the same code as the boot screen's facts.

## Consequences

- No extra cost while the page is closed. The same facts are also entities in Home Assistant.

# 0027. Entity pages, a weather page and a clock screensaver

- Status: Accepted
- Date: 2026-12-08

## Context

Phase 3: every option of the integration must work on this firmware. The integration has entity pages (up to 8
entities with values), weather pages (today and 4 days) and a screensaver with a clock.

## Decision

- One `entities` display page serves entity pages 1-4 (like `grid`, ADR 0012): 8 entities in 2 columns, each an icon
  in its own colour, a name and a value. The integration formats values (units, decimal separator).
- Previous and next run through the grid pages and then the entity pages as one ring, so all pages are reachable
  from the grid button on home.
- A `weather` page shows 5 days (day, icon, high, low, an extra line); tapping the weather icon on home opens it.
- A `clock` page is the screensaver: after `idle_s` seconds without a touch (`screensaver` action, 0 = off) the panel
  shows a large clock, date and outdoor temperature; any touch goes home. Turning the screen off stays with
  `sleep_s` (the display's own sleep).
- Taps on entities send `tap` with page 11-14, for details pages later.

## Consequences

Three more pages in the TFT; their state lives in RAM and only changes are sent (ADR 0022). The integration maps its
entity pages, weather forecast and screensaver settings to these actions.

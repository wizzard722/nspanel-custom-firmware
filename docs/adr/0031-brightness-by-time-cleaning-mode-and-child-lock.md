# 0031. Brightness by time, cleaning mode and child lock

- Status: Accepted
- Date: 2026-12-08

## Context

Phase 4 asks for brightness by time of day, waking the screen on motion, a cleaning mode and a child lock. A panel
in a bedroom must be dim at night also when Home Assistant is away, and a wiped screen must not switch lights.

## Decision

- **Brightness by time** lives in the firmware: `settings` gives the day brightness, `night` the night brightness
  and its window in minutes after midnight (over midnight allowed). The panel checks every minute, on its own
  clock, and sends the backlight only when the level changes.
- **Wake on motion** stays in the integration: it calls `wake` when one of the chosen sensors turns on. The
  firmware needs nothing new for it.
- **Cleaning mode**: touch is off for a number of seconds (30 from the button entity), with a countdown on the clock
  page, then home. A new start restarts the countdown.
- **Child lock**: a switch entity (kept over restarts) and the `child_lock` action turn touch off. It is unlocked
  from Home Assistant, or on the panel by holding the left hardware button for 5 seconds (as planned in phase 4),
  which also ends cleaning mode; three rising beeps confirm it. A press that long is not one a child makes by chance.
- Both block the touch screen only. The hardware buttons keep switching their relays: the panel stays a light
  switch whatever the screen does.

## Consequences

- Night brightness works offline once the time has been synced once since start.
- A long press of the left button now ends at 5 seconds; holding longer is the unlock gesture (when locked).

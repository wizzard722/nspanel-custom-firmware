# 0064. Start the kitchen timer again with the same time

- Status: Accepted
- Date: 2026-12-31
- Changes [ADR 0032](0032-kitchen-timer.md)

## Context

After the kitchen timer had rung, and after a reset, it stood at zero. Paul wants to start it again with the time he had set.

## Decision

- The panel keeps the time the timer was started with. A touch that silences the timer brings that time back, so the next
  tap on play starts it again.
- The reset key does the same while the timer runs or is paused. At rest it clears the time to zero, so twice reset is empty.
- Going on after a pause is not a new start. A time chosen with the wheels or the hardware buttons during a pause is.
  Time added while it runs does not change the time that comes back.
- `timer_stop` from Home Assistant works as the touch: it also stops the ringing, and never clears the time.

## Consequences

- No new key, setting or action. The `timer` event `reset` now also follows a silenced timer, and its `seconds` are the
  time ready to start instead of always 0. NSPanel Control already shows those seconds.
- A restart of the panel still forgets the time.

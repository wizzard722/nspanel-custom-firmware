# 0032. A kitchen timer on the panel

- Status: Accepted
- Date: 2026-12-08
- Changed by [ADR 0064](0064-start-the-timer-again.md): reset and silencing bring back the time it was started with

## Context

Phase 4 asks for a kitchen timer with the buzzer. A timer that depends on Home Assistant for every second would load
the network and stop when Home Assistant restarts.

## Decision

- A `timer` page: the time left, its state, buttons for -1, +1, +5 and +10 minutes, start/pause and reset. It joins
  the page ring when the integration enables it.
- The timer runs on the panel: one tick a second, and only while it runs. At zero the screen wakes, the timer page
  opens and the buzzer plays a short melody three times; any touch on the page silences it.
- While it runs, the status line on home shows the time left, so it is visible without opening the page.
- Home Assistant can start and stop it (`timer_start`, `timer_stop`, e.g. by voice) and hears every change in a
  `timer` event, for automations.

## Consequences

- The timer works without Home Assistant and costs nothing while it does not run.
- One timer per panel. More timers would need a list on the page; not planned.

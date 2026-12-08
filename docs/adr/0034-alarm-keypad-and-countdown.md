# 0034. An alarm keypad and a countdown that runs on the panel

- Status: Accepted
- Date: 2026-12-08

## Context

Phase 4 asks for an alarm with a code and, when the alarm is armed, a countdown that can be dismissed so the panel
stays usable.

## Decision

- An `alarm` page: the alarm's state in its colour, a keypad and up to 4 mode buttons that the integration defines
  (label and key, e.g. Away, Home, Night, Disarm). A mode button sends an `alarm` event with the key and the digits
  typed. **Home Assistant checks the code; the panel never stores or checks it** and clears it after every send.
  Without a code, the keypad is hidden.
- A `countdown` page that counts down on the panel itself (one message to start it, none per second). *Use panel*
  hides it and returns to the page it came from; the countdown then runs on in the status line on home. *Disarm*
  opens the alarm page. `countdown_cancel` ends it, for example when the alarm is disarmed elsewhere.
- The driver starts the countdown on the alarm's `arming` state (and `pending` when triggered), with the exit delay
  as seconds.

## Consequences

- A stolen or opened panel reveals no code.
- The countdown keeps time on the panel even if the network is slow; it can differ from the alarm's own timer by
  a second or so.

# 0044. The hardware buttons set the timer, and a stopwatch

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0032](0032-kitchen-timer.md)

## Context

The kitchen timer was set with keys of 1, 5 and 10 minutes. Paul wants to set hours with the left hardware button and
minutes with the right one, and also with the finger on the screen, and he wants a stopwatch.

## Decision

- The timer page shows hours, minutes and seconds, with an arrow above and below the hours and the minutes. A long press
  on a minute arrow counts 10 minutes. The time stays between 0 and 23:59:59 and can change while the timer runs.
- While the timer page is open and the screen is awake, the left hardware button adds an hour and the right one a minute
  (a long press on the right one 10 minutes). While the timer rings, either button only silences it.
- A new stopwatch page (17) starts, stops and resets on the screen. There the right hardware button starts and stops,
  and the left one resets.
- On these two pages a hardware button does not switch its relay and sends no `hw_button` event. On every other page,
  and with the screen asleep, it does what it did. Holding the left button 5 seconds still unlocks the child lock.
- The stopwatch runs on the panel, also when its page is closed; the status line of home then shows its time. The page
  stays open while it runs: `home_after_s` waits. Integrations turn the page on with `stopwatch_page`.

## Consequences

- New action `stopwatch_page` and event `stopwatch`; the `timer` event has a new state `changed`; the `page` event
  reports the stopwatch as 41. An older integration keeps working, without the stopwatch page.
- `layout.json`: the keys `b_t1` to `b_t4` and the text `t_tleft` are gone from the timer page;
  the texts `t_th`, `t_tm` and `t_ts` and the arrow buttons take their place, and the page `stopwatch` is new.
- A restart of the panel clears the stopwatch, as it does the timer. The stopwatch shows tenths of a second only when it
  stands still, which spares the display.

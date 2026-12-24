# 0044. The hardware buttons set the timer, and a stopwatch

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0032](0032-kitchen-timer.md)

## Context

The kitchen timer was set with keys of 1, 5 and 10 minutes. Paul wants to set hours with the left hardware button and
minutes with the right one, and also with the finger on the screen, and he wants a stopwatch.

## Decision

- Hours, minutes and seconds are three wheels, as in phone clocks: the chosen number large, the numbers beside it dim
  above and below. A finger that moves up turns to a higher number, 12 pixels (2 mm) for each step; a tap on a dim
  number picks it. Each wheel goes round on its own: after 59 comes 0 and the hours stay. Moving sideways changes the page.
- The wheels turn while the timer stands still. While it runs the dim numbers are gone, and only the hardware buttons
  still add time.
- While the timer page is open and the screen is awake, the left hardware button adds an hour and the right one a minute
  (a long press on the right one 10 minutes). While the timer rings, either button only silences it.
- A new stopwatch page (17) starts, stops and resets on the screen. There the right hardware button starts and stops,
  and the left one resets.
- On these two pages a hardware button does not switch its relay and sends no `hw_button` event. On every other page,
  and with the screen asleep, it does what it did. Holding the left button 5 seconds still unlocks the child lock.
- The stopwatch runs on the panel, also when its page is closed; the status line of home then shows its time. The page
  stays open while it runs: `home_after_s` waits. Integrations turn the page on with `stopwatch_page`.

## Consequences

- New action `stopwatch_page` and event `stopwatch`; the `page` event reports the stopwatch as 41. The `timer` event has
  a new state `changed`, sent once, a second after the last step. An older integration keeps working, without the
  stopwatch page.
- `layout.json`: the page `stopwatch` is new. On the timer page `b_t1` to `b_t4`, `t_tleft` and `t_tstate` are gone;
  `t_th`, `t_tm` and `t_ts` take their place, with `t_th0` above and `t_th2` below the hours, and so on.
- A restart of the panel clears the stopwatch, as it does the timer. The stopwatch shows hundredths of a
  second (asked by Paul, 0.13.12), in a component of their own (`t_shund`), so the display paints only those all the time:
  every 70 ms, so their last digit does not stand still.

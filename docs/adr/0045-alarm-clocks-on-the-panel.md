# 0045. Alarm clocks set on the panel

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0044](0044-timer-buttons-and-stopwatch.md)

## Context

RoomControl has alarm clocks per room. On the panel a clock could only be switched on or off with a slot, and stopped
while it rings. Paul wants to make and change them on the panel too, with their light, music and curtains, and see the
same clocks in RoomControl.

## Considered options

- Alarm clocks that the panel keeps and rings itself: they work without Home Assistant, but there would be two lists
  of clocks that can differ, and the panel cannot switch the light or music.
- A page per choice (lamps, player, volume): the display would have to know what RoomControl can do.
- RoomControl keeps the clocks, and the panel shows and changes them. Chosen.

## Decision

- Three pages, called *wakeups* because `alarm` is the alarm panel and `clock` the screensaver: the list (3 clocks a
  page, at most 9, in the page ring), one clock (time, days, once, on), and its options.
- The panel knows time, days, once and on. The time is set as on the timer page, with the arrows or the hardware
  buttons. Light, music and curtains are 6 rows of text from the integration; a tap on a row is an event, and the
  integration answers with the new rows. So a new option needs no new firmware.
- Nothing changes until *Save*: the panel keeps its part of the changes and the integration the options. *Cancel* and
  leaving the page drop both. The switch in the list works at once.
- A clock without days rings once, so taking the last day away selects *Once*.
- Without Home Assistant the panel changes nothing and says that there is no connection when *Save* is tapped.

## Consequences

- New actions `wakeups`, `wakeup` and `wakeup_options`, event `wakeup`, and pages 42 to 44 in the `page` event. An
  older integration keeps working, without these pages.
- RoomControl needs an action to save a clock; its page only appears when the integration turns it on.
- Clocks are removed in RoomControl, not on the panel.
- The time on these pages is always in 24 hours.

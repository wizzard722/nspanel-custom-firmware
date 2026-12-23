# 0026. Home screen: 7 buttons, 4 values and 7 chips

- Status: Accepted; the layout is replaced by [ADR 0041](0041-screens-as-the-mockups.md)
- Date: 2026-12-08

## Context

The first home screen had 4 slots. The integration's home page has 7 buttons, values with icons and up to 7 chips
(status icons), and the hardware buttons have bars. Paul approved a home screen with 7 buttons, 4 values and chips
(plan, phase 3), close to mockup 1 ("Home: clock and weather").

## Decision

Home at 480x320 (right edge kept free, ADR 0021), top to bottom:

- Top bar: the room name (`home_text` field `room`) and 7 chips (`chip` action), icons only.
- Clock and date on the left; weather icon, outdoor and indoor temperature and the status line on the right.
- A row of 4 values (`home_value`): an icon in its own colour and a formatted value, on tiles.
- 7 slots (icon and a short label) and the grid button in one row of 8.
- Two thin bars at the bottom edge for the hardware buttons (`hw_bar`). Until the integration sets a bar, it follows
  its relay, so the bars work without Home Assistant (ADR 0023).

Everything is drawn from the state in RAM and sent only when it changed (ADR 0022). An empty value or chip is hidden.

## Consequences

The integration maps its home buttons, values and chips one to one. Labels of 7 slots are short (about 6
characters); the icon carries the meaning. The API stays version 1: nothing released used the old layout.

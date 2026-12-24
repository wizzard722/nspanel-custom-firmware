# 0053. The alarm page as the mockup

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0034](0034-alarm-keypad-and-countdown.md) and [ADR 0041](0041-screens-as-the-mockups.md)

## Context

The alarm page worked, but did not look like mockup 10, and said nothing when a code was refused. Its check only cleared
the digits. Paul wants an alarm panel before 1.0.

## Decision

- The page follows mockup 10: an icon in a circle with the state's colour, the state, a line of text, a dot for each
  digit, round keys and mode buttons. It keeps the top bar and the theme's colours. The mode buttons stand in rows of two,
  because four labels do not fit in one row.
- A new action, `alarm_info`, holds what is new. More variables in `alarm` would break the integrations that send it
  today: ESPHome refuses a call with a variable missing.
- The check sends the code with the mode the integration names, else with the only mode there is. With more modes and no
  name it is hidden: a key that does nothing, or arms something unexpected, is worse than none.
- Home Assistant judges every code and says so with `error`; the panel does not guess from the state whether it was right.
- The panel does not know how long the code is, so it shows 4 open places and adds dots up to 10 digits. It never sends
  by itself.

## Consequences

- An integration without `alarm_info` works as before, with the new look and a plain shield.
- `layout.json`: `b_k*`, `b_am*` and `t_apin` are gone; `t_k*`, `i_astate`, `t_ainfo` and the touch areas `m_k*` and `m_am*`
  are new. The integration's preview must draw the shapes itself, as for the pages of ADR 0041.

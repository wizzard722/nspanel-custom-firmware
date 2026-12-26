# 0042. Swipe on every page in the ring

- Status: Accepted
- Date: 2026-12-24
- Extends the navigation of [ADR 0041](0041-screens-as-the-mockups.md)
- Changed by [ADR 0062](0062-weather-page-only-from-home.md): the weather is not in the ring

## Context

ADR 0041 gave four pages swiping and page dots; the others kept home and arrow buttons. Paul wants to swipe everywhere,
and chose to include the kitchen timer and the alarm.

## Decision

- Entities, weather, utilities, kitchen timer, alarm and QR code get the same top bar and swiping. Their home and arrow
  buttons go; the content takes the space.
- Weather joins the page ring while it has a forecast, after the entity pages.
- Details and graph keep their back button; a swipe in either direction does the same.
- A swipe does not start on a key of the timer or the alarm: with quick typing a finger slides. Leaving the alarm page
  forgets the typed digits. While the timer rings, a swipe only silences it.
- Messages and the alarm countdown have no swiping: they need an answer.

## Consequences

- No change in the API. The `page` event reports the weather page (20) also after a swipe.
- `layout.json`: `t_etitle`, `t_wtitle`, `t_utitle`, `t_qtitle`, `t_ttitle` and `t_atitle` are now `t_top`; the buttons
  `b_?home`, `b_?prev` and `b_?next` and `t_eindex` are gone; entity rows are touched through `m_e1` to `m_e8`.
- The display cannot follow the finger: the page changes on release, after 60 px (about 1 cm).

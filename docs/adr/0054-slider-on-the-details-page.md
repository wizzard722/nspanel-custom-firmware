# 0054. A slider on the details page, for the speed of a fan

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0028](0028-generic-details-page.md)

## Context

Paul wants to control a fan on the panel. The details page already has power, slower and faster, and shows the speed as
text. Choosing a speed directly was missing. A page of its own for fans would repeat the title, state and buttons, and
the buttons for oscillate, direction and presets need nothing new.

## Decision

- The action `details_slider` puts one bar of 0-100 between the buttons and the back key, with a label and the number.
  `details_show` takes it away, so an entity without a percentage has none.
- It works as the volume bar of the media page: the finger may slide over it, steps of 5, one `detail` event (`index`
  0, `action` `set`) on release. The panel shows the chosen number at once; the integration's next value replaces it.
- The panel does not know the steps of a fan: Home Assistant rounds to the fan's own speeds and the integration sends
  the result back.
- Without Home Assistant it is grey and a touch only shows the hint (ADR 0047).
- It is generic: any entity with a percentage can use it. Curtains have a page of their own.

## Consequences

- An older integration does not send `details_slider` and sees no change.
- Without a slider the touch area is off, so a swipe there changes the page as before.

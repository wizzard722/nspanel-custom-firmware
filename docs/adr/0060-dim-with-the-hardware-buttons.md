# 0060. Dim a light with the hardware buttons after a long press

- Status: Proposed (design only, nothing is built)
- Date: 2026-12-24
- Extends [ADR 0028](0028-generic-details-page.md) and [ADR 0054](0054-slider-on-the-details-page.md)

## Context

Paul wants a long press on a hardware button to open a page of the light, on which the left button dims down and the
right one dims up. When the buttons are not used for a while, the panel goes back to home.

What a long press does today: nothing until the button is released. Only then does the panel send `hw_button` with
`long`, and only when the button was held for at most 30 s. It never switches a relay, also not with `relayN_local` or
`relay_fallback`. So nothing can open while the finger is still on the button.

## Options

- **A page of its own.** It would repeat the title, icon, state, percentage and back key of the details page, and need its
  own actions. Rejected.
- **Home Assistant does the dimming** from events for "pressed" and "released". A lost release would keep dimming, and
  every step waits for the network. Rejected.
- **The details page with its slider, and the panel counts.** Chosen.

## Decision

- `hw_button` gets a third `action`, `hold`: once, 0.8 s after the button went down, while it is still held. `long`
  still follows on release. Home Assistant answers `hold` with the details page of the light, or not at all.
- No `hold` while a message, countdown or ringing timer is on the screen, on the pages where the buttons set the time
  (ADR 0044), or with the child lock or cleaning mode on. In all these cases the button does what it does today.
- The brightness is the value of `details_slider`; there is no second value. A new action `details_dim` (`key`, `idle_s`)
  gives the hardware buttons to that slider: left lowers it, right raises it.
- A press sets the value to the next multiple of 10 at once. Held for 0.5 s it goes on by 5 every 250 ms, so the whole
  range takes about 5 s. It stops at 1 and at 100. Lowering never turns a light off; raising turns on one that is off.
- The value goes to Home Assistant as the slider already sends it: `detail` with `index` 0 and `set`, at most every
  250 ms, and always the last one.
- The slider keeps the chosen value until 2.5 s after the last step, as a tile does (ADR 0050). The last value that Home
  Assistant sent meanwhile is shown after that.
- A press belongs to the page on which it began. The press that opened the page dims nothing until it is released, and
  its release still sends `long`. A press that began on this page switches no relay and sends no `hw_button`, also when the page
  closes before the release.
- The panel reads the button itself, so no release can get lost on the network. A button that is stuck ends at 1 or
  100, and from then on no longer counts as use.
- After `idle_s` without a touch or a button the panel goes home, also with "Back to home after" at 0. A new value from Home
  Assistant does not count as use.
- `details_dim` wakes the screen. Opened from the screensaver, the back key goes home.
- Without Home Assistant dimming stops, the page goes home, and the buttons work as offline (ADR 0047, 0058).
- A minus and a plus stand at the bottom left and right, above the hardware buttons, only while `details_dim` is on. They
  only show what the buttons do. The back key between them becomes narrower on every details page.

## Consequences

- An older integration ignores `hold` and sees no change, except for the narrower back key. An older firmware has no
  `details_dim`, so the integration can tell.
- The buttons do not switch their light while the page is open; the power button on the screen does.
- A connection that breaks without a goodbye is noticed after up to about 2.5 minutes (ADR 0058). Until then the slider
  moves and the light does not follow.
- With the child lock on, dimming this way does not work: holding the left button for 5 s unlocks (ADR 0031).
- Today opening a details page from Home Assistant does not start the time after which the panel goes home; only a touch
  does. `details_dim` has to start it.
- To measure on a real panel: whether 5 s for the whole range feels right.

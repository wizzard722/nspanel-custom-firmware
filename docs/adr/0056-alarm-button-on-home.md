# 0056. A button for the alarm on home, beside the QR code

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0049](0049-qr-code-button-on-home.md)

## Context

Paul wants the alarm on home beside the QR code. Home has six places: up to 5 tiles and the QR code button.

## Decision

- Paul chose from three mockups: the two buttons share the sixth place, each an icon in half of it, so no value has to go.
  Two large buttons with names would cost the fifth tile; an icon in the top bar is hard to hit.
- With only one of the two on, it has the whole place and shows its name.
- A new action `alarm_button` turns it on. Without an icon and colour of its own it takes those of the alarm's state.
- As for the QR code, the panel opens the page itself, and the page is not in the page ring while its button is on.

## Consequences

- With both on, the name of the QR code button is not shown.
- `layout.json`: the touch area `m_qr` is now the right half, `m_al` the left one. The two icons side by side are drawn by the
  firmware, so the integration's preview must draw them itself.

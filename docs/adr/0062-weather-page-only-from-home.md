# 0062. The weather page opens only from home

- Status: Accepted
- Date: 2026-12-26
- Changes [ADR 0042](0042-swipe-on-every-page.md)

## Context

The weather page was in the page ring while it had a forecast, and also opened with a tap on the weather on home. Paul
does not want to swipe past it.

## Decision

- The weather page is not in the page ring and has no page dots. A tap on the weather on home opens it.
- On the page, a swipe to the side goes home, as on the QR code page with its button on
  ([ADR 0049](0049-qr-code-button-on-home.md)). The cross and swiping down or up stay as they are.
- "Weather" stays a choice of **Wake-up page**.

## Consequences

No change in the API or the layout. The `page` event (20) follows only after a tap or on waking up.

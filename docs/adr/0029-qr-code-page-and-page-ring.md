# 0029. A QR code page, and one ring of pages

- Status: Accepted
- Date: 2026-12-08

## Context

The integration can show a QR code (for example guest Wi-Fi). The grid pages and entity pages each had their own
previous/next handling.

## Decision

- A `qrcode` page with a Nextion QR code component (up to 200 characters; the Discovery screen accepts 230), a title
  and a line of text. The code is always black on white, whatever the theme, so phones can read it.
- Grid pages, entity pages and the QR code page form one ring: previous/next on any of them move through all of
  them, and the grid button on home opens the first page of the ring. The button is hidden while the ring is empty.
- The ring is computed in one function (`ring_go`), so a new page kind is added in one place.

## Consequences

All pages beyond home are reachable the same way, without extra buttons on home.

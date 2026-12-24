# 0049. A button for the QR code on home

- Status: Accepted
- Date: 2026-12-24
- Extends the home screen of [ADR 0041](0041-screens-as-the-mockups.md)

## Context

The QR code page is the last one of the page ring, so a guest has to swipe past all others. Paul wants a button for it
on home and chose the look: an icon with a name beside it.

## Decision

- The button takes the sixth place of the tiles, at the right of the upper row. Home has at most 5 tiles, so it is always
  free, whatever is configured. The whole tile can be touched.
- A new action `qrcode_button` turns it on and sets the icon, the icon's colour and the name. `qrcode` stays as it is, so
  an older integration keeps working.
- It shows only while there is a QR code. The panel opens the page itself, so it works without Home Assistant and is
  never grey.
- With the button on, the page is not in the page ring and has no dot (0.13.8, asked by Paul); swiping sideways on it goes
  home. Without the button it stays in the ring.
- The name is one line of 90 pixels in the font of the button pages. A longer name is cut with "…", measured with the
  widths of the font, which `tools/gen_pages.py` reads from the `.zi` file.

## Consequences

- `layout.json` has two more components, `qr_icon` and `qr_label`, the touch area `m_qr`, and the tile as `tiles.qr`.
- After a restart without Home Assistant there is no button, because the panel does not keep the QR code
  ([ADR 0047](0047-keep-working-without-home-assistant.md)).

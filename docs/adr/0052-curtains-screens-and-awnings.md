# 0052. Curtains, screens and awnings: in the tile and on a page of their own

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0050](0050-dim-by-sliding-on-a-tile.md) and [ADR 0051](0051-brightness-as-a-bar-in-the-tile.md)

## Context

Paul wants curtains and screens (outdoor sun shades) on the panel before firmware 1.0. Until now a tile opened and closed
them, and the generic details page had open, stop and close. The position could be read, not set.

## Decision

- `slot_cover` gives a tile the position of its curtain or screen. The part that is covered hangs from the top edge of the
  tile in a soft grey, as the brightness of a light rises from the bottom.
- A finger moving down on that tile covers more, up less, from 0 to 100%, with the steps of ADR 0050. The event `cover`
  comes once, when the finger has rested 0.6 s: a motor would start again for every step.
- A page of its own (`cover`), opened from a tile, not in the page ring: a window with the curtain or screen drawn at its
  position, the percentage, a line of text, and the buttons open, stop and close, as far as they exist. The finger moves
  the fabric on the window, in steps of 5%; one `detail` event is sent when it leaves.
- Three styles: `screen` from the top, `curtain` from both sides, `awning` that is out when it is open. Positions are those
  of Home Assistant (100 = open); only the drawing and the direction of the finger differ.
- What the finger chose stays visible for 2.5 s, then the panel shows what Home Assistant reports, so the drawing follows
  the motor.

## Consequences

- New actions `slot_cover` and `cover`, new event `cover`; without them nothing changes, and the details page still works.
- The slats of a venetian blind (tilt) are not on the page.
- Checked on the simulated display only.

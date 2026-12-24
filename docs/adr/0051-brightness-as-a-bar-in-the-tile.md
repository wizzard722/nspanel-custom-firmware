# 0051. The brightness of a light as a bar in its tile

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0050](0050-dim-by-sliding-on-a-tile.md)

## Context

Paul wants to see how bright a light is on its tile: a soft yellow bar, as wide as the tile, rising from the bottom edge.
The panel already has the number (`slot_dim`). A text component of this display has one solid background, so it cannot
stand on the edge of a bar.

## Decision

- A tile that is on, with a brightness of 1 to 100, has the bar. Its height is `max(4, (height * brightness + 50) / 100)`
  pixels, inside the border and the rounded corners. While a finger slides, it follows the number of the panel itself.
- The colour is 127, 102, 60 on a dark theme and 251, 209, 101 on a light one (luma of the tile colour over half). On a
  tile with a bar the second line is closer to the text colour, and the icon takes the text colour once the bar reaches
  it (from 67%), because the accent colour is hard to see there. Colours and sizes are agreed with the integration, which
  draws the same in its preview.
- Without Home Assistant there is no bar, as the number may be old. The number is kept.
- The firmware draws the texts of all tiles with `xstr`, on every theme, and no longer gives them to their components. A
  text on the edge of the bar is drawn without a background, after the rows under it.
- A change draws only the rows and texts that differ. While a finger slides, the panel draws the newest value once the
  display has taken the last one, and skips the ones in between.

## Consequences

- No change of the API.
- The components of the tiles' texts stay in the TFT, empty; they still give the place, font and alignment.
- Checked on the simulated display only. On a real panel: the edges of letters that cross the bar, and flicker while
  sliding.

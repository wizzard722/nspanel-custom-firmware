# 0048. Background pictures, chosen as a theme

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0010](0010-themes.md), which kept pictures out of a theme

## Context

Paul chose five drawings to have behind the screens, next to the plain background, which stays the default. Texts are
only readable on a picture in colours that suit it. This display cannot make a text component transparent: whether it has
a colour or a part of a picture behind it is fixed in the TFT.

## Decision

- The pictures are in the TFT. **A background is a theme:** the `theme` action's `name` chooses the picture with that name,
  other names show none. So there is no new field, and firmware without the pictures shows the theme's colours only.
- They show on **home and the button pages**. The other pages keep the theme's plain background.
- With a picture, the texts of such a page are hidden and the firmware draws them with `xstr`, on a part of the picture
  or on the colour of their tile (`draw_wall_text`). Without one, nothing changes: the components show the texts.
- The firmware uses a picture only when the TFT has the firmware's own version; an older one may not have it.
- `app.toml` lists the pictures; `tools/gen_pages.py` puts them in the header and in `layout.json` (`backgrounds`, and
  `background` for each page), for the preview of the integration.
- The firmware logs how long the display took to draw a page (DEBUG).

## Consequences

- Each picture makes the TFT about 0.3 MB larger, so its upload takes longer. The display has 16 MB.
- A new picture: 480 x 320, quiet above y = 168, into `pictures/` and `app.toml`, with a theme of the same name in the
  integration.
- The display draws the whole picture at each page change. How long that takes on a real panel is not measured yet.

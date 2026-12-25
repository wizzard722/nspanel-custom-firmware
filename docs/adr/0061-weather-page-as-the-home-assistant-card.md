# 0061. The weather page as the Home Assistant card, with icons in colour

- Status: Accepted
- Date: 2026-12-25
- Extends [ADR 0027](0027-entity-weather-and-clock-pages.md)

## Context

Paul wants the weather page to look like the weather card of Home Assistant: the weather now on top, with a large
icon, the state, the source, the temperature and the high and low of today; five days below it, with icons in colour.
He chose to keep the rain of each day, which that card does not show.

The page had five columns and nothing about now. An icon is a glyph of a font, and a glyph has one colour.

## Options for the icons

- **Pictures.** They have a fixed background, so every theme needs its own set, in two sizes. Rejected.
- **One colour for each condition.** Simple, but a sun behind a cloud is then all yellow or all grey. Rejected.
- **Layers of glyphs.** One glyph for each colour, drawn on top of each other without a background, as the texts over the
  brightness bar ([ADR 0051](0051-brightness-as-a-bar-in-the-tile.md)). Chosen.

## Decision

- A new action `weather_now` (`icon`, `state`, `source`, `temp`, `range`) fills the upper part. `weather_day` stays as it
  is, so the API version stays 1. Without `weather_now` the page shows the icon and temperature of home there.
- `tools/weather_icons.py` is the one source of the icons: shapes, colours and their places. `make_fonts.py` draws the
  fonts Weather48 and Weather96 from it, `gen_pages.py` the firmware's table and `weather` in `layout/layout.json`, for
  the preview of the integration.
- The firmware chooses the colours from the glyph, one set for dark and one for light themes. Without Home Assistant all
  layers are grey. An icon without layers has the accent colour.

## Consequences

The TFT grows by the two fonts, about 17 KB. Icons on home and the screensaver keep one colour. Whether the edges between
the layers are clean on the real display is a step in [panel-test.md](../panel-test.md).

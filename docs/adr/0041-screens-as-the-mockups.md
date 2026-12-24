# 0041. Home, buttons, climate and media look like the mockups

- Status: Accepted
- Date: 2026-12-24
- Replaces the layout of [ADR 0026](0026-home-screen-layout.md) and the climate page of
  [ADR 0033](0033-thermostat-on-the-panel.md)

## Context

The screens were laid out for function: small tiles, square buttons, a row of navigation buttons on every page. Paul
chose to rebuild the panel exactly as the flat dark mockups 1 to 5 (`docs/mockups`): large tiles with the state on
them, an arc for the temperature, page dots, and no buttons on home.

The Discovery display (NX4832F035) has no rounded components, cannot move a component at run time and has no swipe
event. It does have drawing commands (`fill`, `cirs`, `xstr`) and gives the place of a touch (`tch0`; on release only
where the touch began, so a timer of 50 ms follows the finger).

## Decision

- **Shapes are drawn by the firmware** with drawing commands, under text components: tiles, dots, the arc, bars and
  round buttons. A shape is sent only when its look changed, like every text (ADR 0022).
- **Touch areas are hotspots.** Their code in the TFT tells a tap from a swipe (20 px sideways) and sends the touch message
  ESPHome already knows, with component 250 (left) or 251 (right) for a swipe. Mode buttons and the volume bar are one
  hotspot each that reports the zone touched; on the volume bar a slide sets the volume. The display gives a touch only
  to the last component at that place, so the areas for swiping come after all texts. `tools/gen_pages.py` generates this code.
- **Navigation:** swipe, or tap left or right of the page dots; tap the title to go home. Home is part of the page ring.
  The other pages have a cross at the top right, which always goes to home (Paul, after the first test on a panel).
  Pages that are not redrawn (entities, utilities, timer, alarm, QR code) keep their buttons.
- **Home** shows the indoor temperature and the values on at most 5 tiles, 3 in a row, each with a name
  (`home_value_label`) instead of an icon. Its 7 buttons are on a page of their own, right after home.
- **Button pages** show 6 tiles. The API keeps 8 slots per page: slots 7 and 8 come on a page of their own, so
  existing profiles lose nothing. `slot_info` adds the second line and centres a tile (scenes).
- **Climate** (`climate`) and **media** (`media`) are pages with data from Home Assistant: one of each in the ring, and
  one that opens from a tile. The thermostat on the panel (ADR 0033) uses the same climate page.
- The compiled colours are the mockups' (the integration's theme "graphite"); every theme still works. The typeface is
  Inter, drawn by `tools/make_fonts.py`, as in the mockups.
- **Background:** the display keeps the theme's background in `bgc` and gives it to a page and its texts before it
  paints them. The firmware sets `bgc` before it opens a page, and opens the page again when the theme changes: a page
  whose colour changes while it is open is painted again, over the shapes.
- **Waking:** ESPHome drops every command while it takes the display for asleep. A page that must open then waits until
  the display is awake, and a page that was drawn too early is drawn again.

## Consequences

- The API stays version 1. An older integration works: tiles then have no second line and the values have no name.
- `home_value` still takes an icon and its colour, but home does not show them.
- The HMI editor moves texts and touch areas, not the tiles under them: those are in `tools/gen_pages.py`.
- Corners and the arc are not smoothed: the display draws circles without half tones.
- `tests/` draws the screens with the firmware's own code on a simulated display, and checks that a change drawn over
  a page gives the same picture as a new page.

| Home | Buttons | Scenes |
| --- | --- | --- |
| ![Home](../screens/home.png) | ![Lights](../screens/lights.png) | ![Scenes](../screens/scenes.png) |

| Climate | Media |
| --- | --- |
| ![Climate](../screens/climate.png) | ![Media](../screens/media.png) |

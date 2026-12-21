# 0038. Layout as data for the HMI editor

- Status: Accepted
- Date: 2026-12-08

## Context

Phase 4b: change the screens without code, from the NSPanels page. The firmware and the display agree on
component IDs, which come from the order of the components in `tools/gen_pages.py` (ADR 0004). An editor that can
add, remove or reorder components would break that contract and the firmware code that fills them.

## Decision

- The generator writes `layout/layout.json`: every page and component with position, size, font, whether it reports
  touches, its colour role and default text. It is what the editor shows; CI checks that it is current.
- The editor changes only **position, size and font** of existing components. Its result is
  `layout/overrides.json` (`{"components": {"page.component": {"x": .., "y": .., "w": .., "h": .., "font": ..}}}`),
  which the generator applies before it writes the pages and the IDs header. Names, types and order never change,
  so the IDs and the firmware stay the same.
- The generator refuses an override that names an unknown component, changes anything else, uses an unknown font,
  reaches past x = 450 or y = 320, is smaller than 4 x 4, or makes a touch area overlap another one.
- New components or pages remain code changes (layout plus firmware), reviewed as now.

## Consequences

- A layout made in the editor builds into a TFT that the same firmware drives; no firmware update is needed.
- The editor is safe by construction but limited: it moves and resizes, it does not invent new controls.

## Amendment (2026-12-21): theme roles and icons

- The editor may also set a component's **theme roles**, `bg` (`bg`, `tile`, `nav`, `accent`) and `fg` (`text`,
  `muted`), so that its colours follow another role of the theme, and the **icon** of a component in an Icons font
  (`txt`, one MDI glyph; the integration turns the icon's name into its glyph). `layout.json` gives each
  component's current roles.
- Only components that already follow the theme can change role; fixed colours (the QR code) stay fixed.
- A role change also changes the firmware's table of themed components (`nspanel_custom_ids.h`), so it takes a
  firmware build as well as a display build. ESPHome builds the firmware from `main`, so committing
  `overrides.json` is still the only step; the panel needs both the firmware and the display update.
- Adding slots or pages stays a code change (layout and firmware): new components would move the IDs.

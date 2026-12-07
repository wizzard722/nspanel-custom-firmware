# 0004. One layout source for the pages and the component IDs

- Status: Accepted
- Date: 2026-12-07

## Context

The firmware recognises a touch by page and component ID. IDs follow the order of the components, so a layout change can silently break touches.

## Decision

The layout is code: `tools/gen_pages.py` writes the page files and `esphome/nspanel_custom_ids.h` (IDs, slot lookups, theme table). Nobody edits those files by hand; CI fails when they are out of date.

## Consequences

Firmware and display cannot drift apart. Changing the layout means running one script.

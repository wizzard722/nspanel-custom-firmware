# 0059. A chosen place for each item on home

- Status: Accepted
- Date: 2026-12-24
- Extends the home screen of [ADR 0041](0041-screens-as-the-mockups.md)

## Context

Home fills its 5 tiles in order: the indoor temperature, then the values in use, the lower row first. So nobody can
choose which tile shows what or leave a gap, and without the indoor temperature the 4 values never fill all 5 tiles.

## Decision

- A new action `home_places` says for each tile what it shows: nothing, the indoor temperature or a value.
- A tile whose item is empty stays empty. Nothing moves up, so a value that is away for a while does not move the others.
- Home has a fifth value, in `home_value` and `home_value_label`.
- Without `home_places` the tiles are filled in order as before, at most 5, so an older integration changes nothing.
- The places are kept in flash (ADR 0047), so the indoor temperature is in its place after a restart without Home Assistant.

## Consequences

- With 5 values and the indoor temperature one of the six has no tile.
- `home_text` with a space for `temp_in` still hides the indoor temperature, also on its chosen place.

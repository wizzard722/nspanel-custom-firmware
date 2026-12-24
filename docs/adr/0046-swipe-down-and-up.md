# 0046. Swipe down for the thermostat, up for the settings

- Status: Accepted
- Date: 2026-12-24
- Extends the navigation of [ADR 0041](0041-screens-as-the-mockups.md) and the settings of
  [ADR 0043](0043-settings-as-entities.md)

## Context

Paul wants to open the thermostat by moving a finger from the top down, and a page with the settings of the panel by
moving it from the bottom up. Until now moving up or down did nothing.

## Decision

- On every page with the top bar, **down** opens the climate page: the climate entity Home Assistant sent without
  `show`, or else the thermostat on the panel. Without either nothing happens, and the log says so.
- **Up** opens the new page `settings` (21).
- The opposite movement closes them and goes back to the page that was open. So up on a thermostat opened this way
  closes it; a second one opens the settings. Swiping sideways closes them too.
- The settings page holds the eight that a person at the panel would change: brightness, dimmed and asleep; dim, home
  and sleep times; the page after sleep; and the notification sound. Each has a minus and a plus. They set the entities
  of ADR 0043, so Home Assistant shows the change and it stays after a restart. Percentages go in steps of 5, times over
  a list from 10 seconds to an hour.
- Neither is in the page ring or has a page dot (changed in 0.13.6; the thermostat first was). Paul: the thermostat only
  shows by swiping down, the settings only by swiping up.
- Down and up take 60 pixels (about 1 cm), against 20 for a page to the side, so a tap that slides does not open them. They
  must be twice as far as the movement to the side. The finger may start anywhere on the page except on the volume bar.
- Not on the page: child lock, because it would shut the user out, and installation settings such as the temperature
  offset. They stay in Home Assistant.

## Consequences

- With both a climate entity and the thermostat on the panel, the panel shows only the first; the other is set from Home
  Assistant, where it is a `climate` entity.
- No change in the actions; the `page` event reports the settings page as 45. The display sends 252 (down) and 253 (up)
  as the component of a touch.
- Anyone at the panel can change these settings. The child lock blocks this page as it does every other.

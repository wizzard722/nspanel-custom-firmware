# 0021. Screen layout follows the integration's options

- Status: Accepted
- Date: 2026-12-07

## Context

The integration already sets up NSPanel Easy panels with 7 home buttons, 4 home values, up to 7 chips and button
pages of 8 buttons. A layout that holds less would make profiles behave differently per firmware.

## Decision

- Button pages (`grid`) have 8 slots, 4 x 2, from 0.1 on.
- The home page is redesigned in phase 3 to 7 buttons, 4 values and a chip row.
- The doorbell popup starts with text and buttons; a camera picture (10-20 s of drawing on this display) is left out
  until it is asked for again.

## Consequences

One profile works on both firmwares. Tiles on the grid are 100 px wide, enough for an icon and a short label.
API v1 changes from 6 to 8 grid slots before any release, so `api_version` stays 1.

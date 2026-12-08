# 0028. One generic details page, controls defined by the integration

- Status: Accepted
- Date: 2026-12-08

## Context

NSPanel Easy has a details page per domain (light, cover, fan, climate, media player, ...), each with its own
layout and logic in the firmware. That is much code on the ESP32 and in the TFT, and every new domain needs a
firmware update.

## Decision

- The firmware has one `details` page: title, icon, state, an info line and up to 6 control buttons (icon and label).
- The integration decides what is shown and which buttons exist (`details_show`, `details_update`, `details_button`)
  and carries out a tap on a button (`detail` event with the key and the button number), e.g. light: on/off,
  dimmer, brighter; cover: open, stop, close; media player: previous, play/pause, next, volume.
- Back returns to the page the details page was opened from.

## Consequences

New domains and controls need only driver work in the integration, not a new firmware. Sliders are replaced by
step buttons, which also work well on a resistive touch screen.

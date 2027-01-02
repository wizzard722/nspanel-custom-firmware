# 0033. A thermostat on the panel

- Status: Accepted
- Date: 2026-12-08

## Context

The panel has a temperature sensor and two relays. Phase 4 asks for an on-panel thermostat with calibration that
keeps working without Home Assistant.

## Decision

- An ESPHome `thermostat` climate on the panel's own sensor, with a calibration offset (number entity "Temperature
  offset", also settable with the `calibration` action). Heating only: the panel switches a heater or valve.
- It switches a relay only after the integration has chosen one with the `thermostat` action (kept over restarts).
  Until then the relays stay plain light switches. The hardware button of the chosen relay stops toggling it, so a
  press cannot fight the thermostat.
- Minimum run and off times of 5 minutes protect boilers and valves; a dead band of 0.3 degrees.
- A `thermostat` page shows the room and target temperature, -/+ in steps of 0.5, heat and off. It joins the page
  ring while a relay is chosen. Home Assistant sees the same thermostat as a climate entity.
  Since 1.0.8 only with the substitution `thermostat_internal: "false"`: without a relay the entity did nothing, and it
  was taken for the climate entity chosen in the integration, which the climate page shows.

## Consequences

- The room keeps its temperature when Wi-Fi or Home Assistant is down.
- The sensor sits inside the panel, which warms it a little; the offset corrects that per panel. Since
  [ADR 0057](0057-measure-self-heating.md) the panel measures this itself.

# 0065. The display as a light, for its power use

- Status: Accepted
- Date: 2027-01-02

## Context

The NSPanel has no power meter (ADR 0043). With NSPanel Easy, Paul used Powercalc to estimate the power from the
display: an optional part of it makes the display a light entity. Powercalc's library has a measured profile for it,
Sonoff NSPanel-EU, from the brightness of a light entity and the two relays. This firmware only had numbers with the
brightness that is *wanted*, and "Current page" for a display that is off.

## Decision

- A light entity "Display" tells what the backlight does: off, or the brightness now (day, night, dimmed, asleep).
- It can be set too. Off puts the display to sleep; on is the same as a touch; another brightness sets "Display
  brightness", and is then the day brightness.
- It is an ordinary light, under "Controls" on the device page, as with NSPanel Easy. In 1.0.7 it was a configuration
  entity; Paul wants it with the controls.
- It is always there, not an add-on: whoever does not want it disables the entity in Home Assistant.

## Consequences

- An action that turns off all lights of the panel's area also turns the screen off, until a touch. Who does not want
  that gives the entity "Display" another area than the panel.
- No other power or energy sensor on the panel: Powercalc makes those.
- At night, or with the alarm armed, a brightness set on the light changes the day brightness, and the light goes back to
  what the backlight does.
- The firmware needs ESPHome 2026.11 or later, for a light that reports a state without setting it.

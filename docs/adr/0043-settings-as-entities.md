# 0043. Settings of the panel as entities, dimming and sleep

- Status: Accepted
- Date: 2026-12-24

## Context

Paul wants the sensors and settings that a panel with NSPanel Easy shows on its device page in Home Assistant. Some of
those settings (brightness, sleep and home timeouts, temperature offset) are also in the integration's profile, which
is sent to the panel at every connection. An entity would then lose its value at every reconnect.

## Decision

- The settings are ESPHome entities that keep their value over restarts, so they also work without the integration.
- **The last change wins.** The panel remembers in flash the last value Home Assistant sent for each shared setting. Only
  another value counts as a change and goes to the entity; the same value sent again changes nothing.
- **Dimming** after "Timeout dimming" to "Display brightness dimmed", never brighter than the day or night brightness.
- **Sleep** after "Timeout sleep". With "Display brightness sleep" at 0 the display itself goes off, as before. Above 0
  the clock page shows at that brightness.
- Both wait while a message, countdown or kitchen timer needs the screen, except the display's own sleep, which does not
  know about them.
- **`night_now`** keeps the panel at "Display brightness dimmed", also when it is touched, e.g. while the alarm is armed:
  one dimmed level, as NSPanel Easy has. The integration must not send another day brightness for this: that is a change,
  so it would overwrite "Display brightness", and the end of it would do so again.
- **Wake-up page**: the page after sleep and after a touch on the clock; home when the chosen page is not in use.

Not taken over from NSPanel Easy:

- Display model: this firmware is for the EU panel only.
- Background type: the theme is in the integration's profile. It also colours the icons and tiles it sends, so a panel
  that changes only its background would show light icons on a light page.
- Power and energy: the NSPanel has no power meter.

## Consequences

- A setting changed on the entity differs from the profile, and the integration does not show that.
- To put the profile's value back, change it in the profile, or set the entity by hand.

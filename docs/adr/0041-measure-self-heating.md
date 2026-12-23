# 0041. The panel measures its own self-heating

- Status: Accepted
- Date: 2026-12-23

## Context

The temperature sensor sits inside the panel, next to electronics that warm it. ADR 0033 left the correction to a
fixed offset set by hand. That needs a good thermometer, and room thermometers differ among themselves. A fixed offset
is also wrong for the first hour after a power cut, when the panel is still cold. The wall matters in two ways: it holds
the panel's heat (more self-heating), and it may itself be colder or warmer than the room (e.g. an outside wall).

## Decision

- The panel measures the difference itself, where it hangs: its reading in the first minute after a cold start,
  compared with its reading when it has warmed up (60 minutes, `self_heating_warmup_min`).
- A cold start is a start after a power loss of at least 60 minutes (`self_heating_off_min`). A restart, an OTA update
  or a short power cut is not. To know how long the power was off, the panel saves the time every 10 minutes and
  compares it with the first time it gets from Home Assistant. When it cannot be sure, it does not measure.
- The result is in the number **Self-heating** and is subtracted from the reading. Results below 0 or above 10 °C are
  ignored. A later measurement counts for half, because a room that warms up in the same hour spoils a measurement.
  Setting the number to 0 makes the next measurement count in full.
- The correction follows the warmth: it grows from nothing to full after a cold start and is there at once after a
  restart. The assumed curve is exponential and 95% done after the warm-up time.
- **Measure self-heating** (switch, on by default) turns measuring off; the number then stays as it is.
- **Temperature offset** stays, for what the panel cannot measure: a wall that is colder or warmer than the room.
- No reference sensor from Home Assistant: it would copy that sensor's error, and the thermostat must work offline.

## Consequences

- No thermometer needed for the self-heating, and the wall's insulation is part of the measurement. After moving the
  panel, set Self-heating to 0 and measure again.
- Nothing is measured until the panel has been without power for more than an hour (at least 70 minutes, because the
  time is saved every 10), and has been on with Home Assistant connected before that.
- The room must keep its temperature during the measurement. After a real power cut the heating may warm the room in
  that hour, and the result is then too high.
- A restart during the hour, also the one after a TFT upload, ends the measurement without a result.
- An offset that was set by hand to correct self-heating must go back to 0, or the panel corrects twice.
- The warm-up curve is an assumption until it has been compared with a real panel.

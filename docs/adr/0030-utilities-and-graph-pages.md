# 0030. A utilities page, and a graph page for home values

- Status: Accepted
- Date: 2026-12-08

## Context

The integration has a utilities (energy) dashboard with a grid group, six own groups and a home group, each with two
values and a flow direction, and home values that can have a 24-hour graph from the recorder. Both must work on this
firmware too (phase 3: parity with the integration's options).

## Decision

- A `utilities` page with 8 groups in a 4 x 2 grid. Each group has an icon in its own colour, a label, two values
  and an arrow for the flow (in, out or none). It joins the page ring (ADR 0029) before the QR code page while the
  integration has it enabled.
- A `graph` page with a Nextion waveform 288 pixels wide: one pixel per 5-minute period over 24 hours, so a point
  never needs scaling on the panel. Next to it: the value now, highest, lowest and mean.
- The integration does the maths: it reads the 5-minute means from the recorder, chooses the range (the home value's
  own bounds, else the lowest and highest value), fills gaps and sends whole numbers 0-255. The firmware only maps
  them to the waveform's height and draws them. Texts come formatted.
- The firmware keeps the last points in memory, so the graph is drawn again without Home Assistant when the page
  is opened again (for example after the screensaver).
- A tap on a home value sends a `tap` event with page 40; the integration decides what it opens: the graph when the
  value has one, else the details page.

## Consequences

- The ESP32 parses a short list of numbers once per graph and sends about 290 short commands; no floating point
  or history on the panel.
- The graph is refreshed when it is opened; while it is open only the value now changes. A graph left open for
  hours does not grow; opening it again shows the newest 24 hours.

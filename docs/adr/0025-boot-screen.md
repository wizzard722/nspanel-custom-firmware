# 0025. Boot screen with device info and a start-up log

- Status: Accepted
- Date: 2026-12-08

## Context

When a wall panel does not come up, the cause (no Wi-Fi, no Home Assistant, no configuration, display not
answering) is invisible without a laptop and the ESPHome logs. Paul asked for a start-up screen with the general
device data and a log of what the device is doing.

## Decision

- A `boot` page (page 3) is the display's first page (`program.nx`). Its layout is mockup 11 "Classic", chosen by
  Paul, drawn for the real 480x320 screen: "Starting up" with the node name, "step N of 6" and a percentage, a bar of
  6 steps (display, Wi-Fi, Home Assistant, time, configuration, ready), and two boxes with an accent border: 9 device
  facts on the left (firmware, start reason, ESPHome, IP, Wi-Fi signal, MAC, free heap, free PSRAM, uptime; refreshed
  every 2 s while shown) and the last 14 log lines on the right in ESPHome style
  (`02.85 I wifi: Connected to 'Home', -58 dBm`), warnings amber and errors red.
- The boxes use a 12 px monospaced font drawn from JetBrains Mono (OFL) by `nxwright font` in CI, so log lines
  line up as in a terminal.
- The firmware writes each step with `boot_log()`: power on or restart, display ready, Wi-Fi connected or lost,
  Home Assistant connected, configuration received, display power cycles. Each line also goes to the ESPHome log.
  Lines from before the display is up are kept and shown once it is.
- The panel leaves the boot screen for home when the configuration arrives (`config_done`), or after 90 s without
  Home Assistant, because the panel must work without it (ADR 0023). With no Wi-Fi credentials the setup hotspot
  page takes over.
- After a display-only restart (watchdog or TFT upload) the panel goes straight back to home: the boot screen is for
  the start of the ESP32 only.
- The log is a small ring buffer in RAM; the boot screen sends only changed texts (ADR 0022).

## Consequences

Start-up problems can be read on the panel. The page costs one page in the TFT and a few hundred bytes of RAM.
The page event reports the boot screen as page 8.

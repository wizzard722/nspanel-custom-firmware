# 0025. Boot screen with device info and a start-up log

- Status: Accepted
- Date: 2026-12-08

## Context

When a wall panel does not come up, the cause (no Wi-Fi, no Home Assistant, no configuration, display not
answering) is invisible without a laptop and the ESPHome logs. Paul asked for a start-up screen with the general
device data and a log of what the device is doing.

## Decision

- A `boot` page (page 3) is the display's first page (`program.nx`). It shows the device name, firmware, API and
  ESPHome version, Wi-Fi network and signal, IP and MAC address, and the last 7 start-up steps with a timestamp.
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

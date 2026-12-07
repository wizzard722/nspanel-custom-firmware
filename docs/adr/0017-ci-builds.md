# 0017. CI compiles the firmware and builds the TFT

- Status: Accepted
- Date: 2026-12-07

## Context

A local ESPHome or nxwright build is not always possible, and a TFT that does not match the source is a silent bug.

## Decision

GitHub Actions compiles the firmware (with and without the Bluetooth proxy), checks that generated files are current and builds the TFT on every push; on `main` it commits `hmi/nspanel_custom.tft`.

## Consequences

The TFT in `main` always matches its source, and `tft_url` can point to it. Every push costs a few minutes of CI.

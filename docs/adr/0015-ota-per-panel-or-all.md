# 0015. Updates per panel or for all panels

- Status: Accepted
- Date: 2026-12-07

## Context

Firmware and TFT are two separate things to update, and an update of twelve panels at once must not take the house down.

## Decision

Firmware goes through the ESPHome dashboard, as the integration already does. The TFT goes through the `upload_tft` action. The integration offers both per panel and for all panels, one panel at a time, firmware before TFT.

## Consequences

Updates are slow for many panels, but never leave every panel blank at once.

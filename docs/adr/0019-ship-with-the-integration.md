# 0019. Ship the TFT and the firmware package with the integration

- Status: Proposed
- Date: 2026-12-07

## Context

Panels download their TFT from GitHub today. That depends on the internet and on GitHub, and is slower than the
local network. The integration already builds and installs firmware through the ESPHome dashboard.

## Decision

- **TFT:** on every release, CI copies `hmi/nspanel_custom.tft` into the integration (as a release asset that the
  integration fetches once, or in its own folder). The integration serves it from Home Assistant and passes that
  local URL to `upload_tft`.
- **Firmware:** the integration ships the ESPHome package files (`esphome/*.yaml`, `*.h`) of the matching
  release and writes each panel's YAML with them. The ESPHome dashboard builds per panel, as now. No prebuilt
  `.bin`, because each panel has its own name, keys and add-ons.
- The integration pins one firmware release, as it pins the NSPanel Easy release in `upstream.json`.

## Consequences

TFT uploads run over the local network: faster, and working without internet. The integration and the firmware
release together. A 7 MB TFT in the integration's download is large for HACS; a release asset fetched on first
use avoids that.

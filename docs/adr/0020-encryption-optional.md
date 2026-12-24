# 0020. Encrypted connection, on by default, can be switched off

- Status: Accepted
- Date: 2026-12-07

## Context

The panel talks to Home Assistant over the ESPHome native API. Without encryption anyone on the network can read
the traffic and send actions to the panel (switch relays, show messages, upload a TFT). Some users want a quick test
setup without keys.

## Decision

- Encryption is an add-on package, `esphome/addon_encryption.yaml`, that sets `api.encryption.key`. The example
  configuration includes it, so new panels are encrypted; removing the line switches it off.
- ESPHome secures OTA updates with the same key, so there is no separate OTA password (ESPHome advises against it:
  it costs flash and RAM). *Changed 2026-12-26:* the key alone only offers encryption; the panel then still accepts
  updates without it, from anyone on the network. `encryption:` under `ota:` makes it required. The examples set it.
  The add-on package does not: it would refuse a configuration that still has an OTA password, and the first update
  of a panel with firmware from before ESPHome 2026.9.
- The TFT is downloaded over HTTPS when it comes from GitHub, and over the local network from Home Assistant
  when the integration serves it (ADR 0019).
- CI compiles the firmware with and without encryption.

## Consequences

Encrypted by default, with one line to turn it off. The integration's YAML writer (plan phase 2) gets a switch for
it and creates a key per panel.

# 0013. Bluetooth proxy as an optional package

- Status: Accepted
- Date: 2026-12-07

## Context

A Bluetooth proxy is useful in many rooms but costs memory and radio time, and disturbs a TFT upload.

## Decision

`esphome/addon_bluetooth_proxy.yaml` is a separate package. It scans only while Home Assistant is connected and stops scanning before a TFT upload, through the `before_tft_upload` script.

## Consequences

Off by default. Add-ons extend `before_tft_upload` to free resources.

## Amendment, 2026-12-24

Paul wants to see on the panel that the proxy is configured and active. Home shows a Bluetooth icon as the first status
icon, beside Wi-Fi, while the proxy is in the firmware, Home Assistant is subscribed to it and it scans. Scanning pauses
between rounds and during a connection, so the icon stays for 30 seconds after the last scan. It is the panel's own
icon: no action sets it, and all 7 chips stay available.

# 0013. Bluetooth proxy as an optional package

- Status: Accepted
- Date: 2026-12-07

## Context

A Bluetooth proxy is useful in many rooms but costs memory and radio time, and disturbs a TFT upload.

## Decision

`esphome/addon_bluetooth_proxy.yaml` is a separate package. It scans only while Home Assistant is connected and stops scanning before a TFT upload, through the `before_tft_upload` script.

## Consequences

Off by default. Add-ons extend `before_tft_upload` to free resources.

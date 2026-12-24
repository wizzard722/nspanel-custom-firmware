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
icon: no action sets it, and all 7 chips stay available. It has the size of the Wi-Fi icon, so it is a component of its
own (`i_bt`, Icons16) in the place of `c1`. From 1.0.1 the chips have that size too (Paul); Icons16 then holds every icon.

## Amendment, 2026-12-24: the Bluetooth stack in PSRAM

`esp32_ble: use_psram: true` puts the tables and buffers of the Bluetooth stack in PSRAM: 11 KB less static internal RAM,
and what the stack allocates while it runs comes on top. The Bluetooth controller itself still reserves 55 KB of internal
RAM, so the total that ESPHome reports is 124,580 bytes with the proxy and 180,736 without.

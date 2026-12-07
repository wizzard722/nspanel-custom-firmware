# 0012. Use all of the panel's memory

- Status: Accepted
- Date: 2026-12-07

## Context

The NSPanel has 4 MB flash and 4 MB PSRAM, but the PSRAM sits on non-standard pins (clock 5, chip select 18), and ESPHome's defaults do not use it.

## Decision

`flash_size: 4MB`, `psram` with the pins set through `CONFIG_D0WD_PSRAM_CLK_IO`/`CS_IO`, large allocations and Wi-Fi/network buffers in PSRAM, and `ignore_not_found: false`. Heap and PSRAM are reported as diagnostic sensors.

## Consequences

Room for the Bluetooth proxy and for more pages and slots. A panel without working PSRAM fails to boot loudly instead of running short of memory.

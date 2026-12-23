# 0014. Fast and stable TFT upload

- Status: Accepted
- Date: 2026-12-07

## Context

At 115200 baud a TFT of several MB takes many minutes, and a dropped HTTP read breaks the upload.

## Decision

Uploads run at 921600 baud, with 5 HTTP retries and a 15 s timeout, after `before_tft_upload` has freed the radio. The TFT is kept small: only the fonts the pages use, with a Latin subset as the next step.

Both sides change to the upload rate, and the display stops confirming commands, before ESPHome's `upload_tft` starts
(added 2026-12-23). ESPHome itself changes the UART rate right after it writes the upload command, which drops the
bytes still in the send buffer, and takes a late answer to an older command for the display's ready byte.

A failed upload gets a power cycle of the display and one retry at 115200; when that fails too, the panel restarts.
The log tag `nextion.upload` is always at DEBUG, because ESPHome reports the progress there (one line per 4 KB).

The 48 px icon font holds only the weather icons (added 2026-12-24); it was 2.0 of the 4.4 MB.

## Consequences

About 8x faster than 115200. The URL can be given per upload, so the integration can serve its own copy.

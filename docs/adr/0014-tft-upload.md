# 0014. Fast and stable TFT upload

- Status: Accepted
- Date: 2026-12-07

## Context

At 115200 baud a TFT of several MB takes many minutes, and a dropped HTTP read breaks the upload.

## Decision

Uploads run at 921600 baud, with 5 HTTP retries and a 15 s timeout, after `before_tft_upload` has freed the radio. The TFT is kept small: only the fonts the pages use, with a Latin subset as the next step.

## Consequences

About 8x faster than 115200. The URL can be given per upload, so the integration can serve its own copy.

# 0010. Themes as colour sets, sent at runtime

- Status: Accepted
- Date: 2026-12-07

## Context

Colours baked into the TFT would need a new TFT per theme, and a TFT upload takes minutes.

## Decision

A theme is a set of seven RGB565 colours (background, tile, navigation, text, muted, accent, pressed). The `theme` action sends it; the firmware repaints every component from a table generated with the pages (ADR 0004). The integration keeps themes as files, so a new theme is a new file.

## Consequences

Switching a theme is instant and needs no upload. Pictures and fonts are not part of a theme.

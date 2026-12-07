# 0003. The display as text, compiled with nxwright

- Status: Accepted
- Date: 2026-12-07

## Context

The Nextion Editor runs only on Windows and stores a project as one binary file, which cannot be reviewed or merged.

## Decision

The display lives as text in `hmi/src/nspanel_custom/` in the nxwright format (Apache 2.0). nxwright, pinned to one commit, compiles it to the TFT on Linux, in CI.

## Consequences

Changes to the display are readable diffs. The Nextion Editor can still open a project file built by nxwright. The Nextion firmware itself is not ours: nxwright downloads the Nextion Editor 1.68.2 firmware at build time.

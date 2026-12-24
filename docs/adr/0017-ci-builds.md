# 0017. CI compiles the firmware and builds the TFT

- Status: Accepted
- Date: 2026-12-07, changed 2026-12-24

## Context

A local ESPHome or nxwright build is not always possible, and a TFT that does not match the source is a silent bug.

## Decision

GitHub Actions checks that generated files are current, compiles the firmware and builds the TFT on every push. It commits `hmi/nspanel_custom.tft` on `main`, and on a branch when the commit message has `[tft]`.

- A branch compiles one variant of the firmware: encryption and the Bluetooth proxy on. Every compile error up to 2026-12-24 showed in that variant.
- `main`, and a run by hand (*Run workflow*), also compile it without add-ons and without Wi-Fi settings.
- The *Release* workflow refuses a commit of `main` that has no green build. Do not put `[skip ci]` in the last commit before a release.
- The compiler cache (ccache) is kept between builds.

## Consequences

The TFT in `main` always matches its source, and `tft_url` can point to it. Every push costs a few minutes of CI. An error in only the other two variants shows on `main`, not on the branch.

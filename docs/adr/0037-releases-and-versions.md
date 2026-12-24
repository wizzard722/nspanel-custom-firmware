# 0037. Releases and versions

- Status: Accepted
- Date: 2026-12-08

## Context

Phase 5: the integration must be able to pin a firmware release, and a panel must get the display file that
belongs to its firmware. Until now everything followed `main`.

## Decision

- Versions follow Semantic Versioning. The project version in `nspanel_custom.yaml` (`esphome > project >
  version`, which `FIRMWARE_VERSION` takes over) and a section in `CHANGELOG.md` name the version; the major number changes only when the API changes in a way an older integration cannot follow.
- A release is made by hand with the *Release* workflow once `main` is green: it checks the version and the
  changelog, tags `main` as `v<version>` and publishes a GitHub release with `nspanel_custom.tft` and the notes.
- A device configuration chooses its release with `firmware_ref` (a tag, or `main`) and the same tag in its
  `packages` lines. The display URL is built from `firmware_ref`, so firmware and display always match.
- Releases before 1.0 are pre-releases; 1.0 follows the tests on a real panel.

## Consequences

- Panels can stay on a known release while `main` moves on.
- A tag is public and permanent: a release is a deliberate step, never automatic on a push.

## Amendment (2026-12-23): the TFT carries its version

- Firmware and TFT are updated separately, so they can differ. `tools/gen_pages.py` writes the project version into
  the TFT (global variable `boot.v_tft`); CI fails when the two are not the same in the sources.
- At every start of the display the firmware reads the variable and publishes it as the text sensor **TFT version**,
  next to **Firmware version**. When they differ, the start-up log shows a warning; nothing is blocked.
- One number for both, not a second one for the TFT: they are built and released together.

## Amendment (2026-12-24): test builds have a number too

- Every build that is handed out for installing, also from a branch, gets the next patch number, for firmware and TFT.
  With the same number the panel cannot see that the TFT changed (ADR 0039) and nobody can tell which build it runs.
- A release takes the number of the build that was tested, so releases may skip numbers.

## Amendment (2026-12-24): 1.0.0 before the panel tests

- 1.0.0 holds all test builds since 0.11.0. Paul chose the number before the tests in `docs/panel-test.md` were done, so it
  is published as a pre-release. It becomes a normal release after those tests; fixes until then are 1.0.x.

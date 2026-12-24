# 0039. Automatic TFT update after the start

- Status: Accepted
- Date: 2026-12-23

## Context

Firmware and TFT belong together and share one version (ADR 0037), but a firmware update leaves the old TFT on the
display until someone presses **Upload TFT**. An upload blanks the display for minutes and ends in a restart, also
when it fails, so doing it automatically can become an endless circle.

## Decision

- After every start the panel compares the version it reads from the display with its own. When they differ, it
  uploads `tft_url` by itself. A display that answers but has no version (a TFT from before 0.10.0) counts as different.
- It waits until the panel has fully started: boot screen done, network there, then `tft_auto_update_delay` (60 s).
  It also waits for a message, countdown, kitchen timer or cleaning mode to end.
- It first asks the server whether the file is there. If not, the display is left alone and the panel asks again
  after an hour; this does not count as a try. It asks in the background, so the panel keeps working meanwhile.
- (2026-12-24) It also asks for `<tft_url>.version`, which CI writes beside the TFT. Another version than the firmware's
  is not uploaded: a branch moves on, so its TFT can be newer than the installed firmware (seen on the test panel:
  firmware 0.12.5 with a newer TFT), or older while CI still builds it. A server without that file is trusted.
- At most `tft_auto_update_tries` (2) uploads per firmware version. The count is written to flash before the upload
  starts, so a restart or a power cut does not reset it. It starts again when the versions match or with other
  firmware. After the last try the log says so, and **Upload TFT** still works.
- A display that connects but never becomes ready also gets the upload (seen on the test panel, 2026-12-24).
- A display that does not answer at all only gets another upload when an automatic one was started before for this
  firmware; otherwise the cause is not the TFT.
- The switch **Automatic TFT update** (on by default, kept over restarts) turns it off per panel.

## Consequences

- One firmware update brings both parts up to date, without Home Assistant doing anything.
- The panel compares with its own firmware; it does not look for new releases. New firmware is still installed from
  the Device Builder or the NSPanels page.
- The automatic upload uses `tft_url` (GitHub by default), so the panel needs internet or a `tft_url` on the local
  network. A TFT put on by hand with another version is replaced at the next start, unless the switch is off.
- `firmware_ref` must name the same release as the `packages` lines. If not, the uploaded TFT never matches, and the
  panel stops after its tries.
- A TFT that changed without a new version is not noticed.
- An upload stops the rest of the firmware while it runs (relays keep their state).

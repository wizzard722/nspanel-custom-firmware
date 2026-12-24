# 0055. A screensaver that moves, with weather or pictures

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0027](0027-entity-weather-and-clock-pages.md) and [ADR 0043](0043-settings-as-entities.md)

## Context

Paul wants a screensaver. There was a clock page after some time without a touch, but it was off, only the integration
could turn it on, and it was a small clock that never moved, so it could leave a mark on the screen.

## Decision

- Three entities, kept on the panel: **Timeout screensaver** (0 = off), **Screensaver** (clock, clock and weather, all
  pictures in turn, or one of the five pictures) and **Screensaver picture time**.
- The existing action `screensaver` sets the timeout; the last change wins, as for the other shared settings (ADR 0043).
  So the integration needs no change.
- The firmware draws the whole page. Every minute the clock stands somewhere else, on a picture only in its quiet upper
  half. This display cannot move a text component.
- A picture has its own text colours (`BACKGROUND_COLORS`), as the panel's theme may be light and the picture dark.
- It uses the same timer as dimming and sleep: not while a message, countdown, kitchen timer or stopwatch needs the
  screen. `wake` ends it. After it the panel opens the "Wake-up page".
- Asleep with "Display brightness sleep" above 0, the panel shows the same screen at that brightness.

## Consequences

- With "Display brightness sleep" at 0 the display goes off after "Timeout sleep", also during the screensaver. The
  screensaver only shows when its timeout is the shorter one.
- The screen is drawn again every minute. On a picture that may be seen as a short flash; to be checked on a real panel.
- The preview of the integration does not know the new look.

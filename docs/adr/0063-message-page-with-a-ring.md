# 0063. The message page with a ring, the time and the time left

- Status: Accepted
- Date: 2026-12-30
- Changes the look of [ADR 0036](0036-message-queue-with-priority.md); the queue and the API stay

## Context

The message page was the last one with only a title, a text and square buttons. The level of a message showed only in
the colour of its title. Paul chose design A of three mockups: a ring with an icon, as on the alarm page
([ADR 0053](0053-alarm-page-as-the-mockup.md)).

## Decision

- **A ring with an icon** shows the level: message (blue), warning and doorbell (the theme's accent), alarm (red). Blue
  and red have a darker shade on a light background. The level's name stands at the top left.
- **The time the message came** stands at the top right, with behind it how long it stays, counting
  down ("21:48 · 23 s", since 1.0.6); "1/3" in the middle while more wait.
- **A bar** over the buttons shrinks until the message closes by itself. Without a timeout there is none.
- **Buttons:** OK, and beside it the action in the level's colour. Without an action OK takes the whole width. Touch areas
  cannot move on this display, so the firmware then takes a touch on the right half as OK, also without Home Assistant.
- **Line breaks:** the display breaks a line in the middle of a word, so the firmware puts the breaks between words. A
  title or a button that is too long ends in "…".
- The four icons are in a small font of their own, `Icons44`.

## Consequences

- No change in the API. The integration cannot choose the icon; it follows from `level`.
- The text is smaller (19 instead of 22 pixels) and beside the ring: 7 lines. The limit of 255 bytes stays.
- The components of the page have other names in `layout/layout.json`.

![A doorbell message](../screens/notify.png)

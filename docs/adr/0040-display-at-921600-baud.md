# 0040. The display runs at 921600 baud

- Status: Accepted
- Date: 2026-12-24

## Context

At 115200 baud a page of 2 KB of commands takes about 170 ms to send. The test panel took a TFT upload at 921600 baud,
so its display and wiring handle that rate. At that rate commands can arrive faster than the display carries them out,
and its 1024-byte serial buffer drops everything when it overflows.

## Decision

- The TFT sets 921600 baud when it starts (`program.nx`), and the ESPHome UART starts at the same rate. When only the
  display restarts, both are still at the same rate.
- Drawing commands wait in a queue of our own. Every 10 ms the panel sends as many as fit: the unanswered commands are
  at most 768 bytes together. After 500 ms without any answer the missing answers no longer count. (First the panel
  waited at most 5 ms before a command; too short for the shapes of ADR 0041, seen on the test panel as
  `Serial buffer overflow`, and it blocked the main loop for up to 0.8 s.)
- A page change empties the queue, and nothing is drawn until the new page reports, or 2 s have passed.
- After an overflow the page is drawn again.
- While the display does not answer, the panel changes between 921600 and 115200 every 5 s. This finds the Sonoff
  display software and a TFT older than 0.11.0.

## Consequences

- Sending is up to 8x faster; drawing itself is not.
- Order of an update: firmware first, then the TFT. Firmware 0.10.0 or older gets no answer from a newer TFT; install
  newer firmware again to recover.
- `Serial buffer overflow` in the log means that commands went out past the queue, or that the limit is too high.

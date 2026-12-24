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
- Before a drawing command the panel waits until the unanswered commands and this one are at most 768 bytes
  (`nspanel_custom_pace.h`). When no room comes within 500 ms, it stops counting the unanswered ones. (Changed
  2026-12-24: the first version waited at most 5 ms while more than 12 were unanswered. The display needs longer than
  that for some commands, and its buffer overflowed on the test panel.)
- While the display does not answer, the panel changes between 921600 and 115200 every 5 s. This finds the Sonoff
  display software and a TFT older than 0.11.0.

## Consequences

- Sending is up to 8x faster; drawing itself is not.
- Order of an update: firmware first, then the TFT. Firmware 0.10.0 or older gets no answer from a newer TFT; install
  newer firmware again to recover.
- `Serial buffer overflow` in the log means commands went out without `pace`, or the limit is too high.

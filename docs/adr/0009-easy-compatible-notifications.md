# 0009. NSPanel Easy compatible message actions

- Status: Accepted
- Date: 2026-12-07

## Context

RoomControl and other tools already send messages with NSPanel Easy's `notification_show` and `notification_clear`, and find panels by those actions.

## Decision

The firmware also offers `notification_show(label, message)` and `notification_clear`, with NSPanel Easy's fields.

## Consequences

RoomControl works with these panels without a change. New work uses `notify`, which has more options.

## Amendment (2026-12-24): one message, replaced by the next

With the queue of ADR 0036 a second `notification_show` waited behind the first, and `notification_clear` closed every
message on the panel. RoomControl clears a while after its last message, so that last one could go unseen. The message
of `notification_show` now has a fixed id: a new one replaces it, and `notification_clear` closes only that one.

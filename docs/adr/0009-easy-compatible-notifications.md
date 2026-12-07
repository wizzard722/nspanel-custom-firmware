# 0009. NSPanel Easy compatible message actions

- Status: Accepted
- Date: 2026-12-07

## Context

RoomControl and other tools already send messages with NSPanel Easy's `notification_show` and `notification_clear`, and find panels by those actions.

## Decision

The firmware also offers `notification_show(label, message)` and `notification_clear`, with NSPanel Easy's fields.

## Consequences

RoomControl works with these panels without a change. New work uses `notify`, which has more options.

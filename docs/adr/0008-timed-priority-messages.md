# 0008. Messages with a timeout, a level and a confirm

- Status: Accepted
- Date: 2026-12-07

## Context

Messages must reach the panels, go away by themselves, stand out when urgent and tell Home Assistant when they were seen.

## Decision

`notify` has `timeout_s` (0 = until OK), `level` (`info`, `warning`, `alarm`) with its own colour and sound, and `notify_id`. Closing fires `notify_closed` with the reason (`ok`, `timeout`, `cleared`) and the id. A new message replaces the one shown.

## Consequences

One message at a time; a queue, if needed, belongs in the integration. The panel returns to the page it came from.

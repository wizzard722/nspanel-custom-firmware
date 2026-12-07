# 0011. Everything configurable from the integration

- Status: Accepted
- Date: 2026-12-07

## Context

Formats differ per house: decimal comma or point, units, date and time formats, languages, timings.

## Decision

Every display choice is a field of an action (`settings`, `theme`, ...) with a default in the firmware. Nothing that a user may want to change is a constant on the panel.

## Consequences

The API grows with each option. Defaults keep a panel usable before the integration has spoken.

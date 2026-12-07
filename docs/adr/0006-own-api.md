# 0006. Own API over ESPHome events and actions, versioned

- Status: Accepted
- Date: 2026-12-07

## Context

The integration talks to NSPanel Easy through ESPHome events and actions (its ADR 0003). We need the same kind of contract, but our own.

## Decision

API v1 in `docs/api.md`: the panel fires `esphome.nspanel_custom` events with `type`, `api_version` and `firmware_version`; the integration calls ESPHome actions. `api_version` goes up only for breaking changes.

## Consequences

The integration can support both firmwares side by side. Adding an action or a field does not break older integrations. Event values arrive as strings.

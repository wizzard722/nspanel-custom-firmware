# 0005. The panel only draws; the integration decides

- Status: Accepted
- Date: 2026-12-07

## Context

Putting entities and behaviour in the firmware means a new firmware for every change, per panel.

## Decision

The display has generic slots (an icon, a label, a state, colours). The integration fills them and decides what a tap does. The firmware has no Home Assistant entity IDs.

## Consequences

One firmware serves every panel and room. All logic sits in Python, where it is tested (as in the integration's principle 9). The panel needs its configuration after each start (ADR 0007).

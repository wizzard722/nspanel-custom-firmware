# 0002. ESPHome's own nextion component, no external component

- Status: Accepted
- Date: 2026-12-07

## Context

NSPanel Easy ships an external C++ component. An external component gives full control but has to follow every ESPHome change itself.

## Decision

We use ESPHome's built-in `nextion` display component and keep our own C++ to one header (`esphome/nspanel_custom.h`) with state and drawing helpers, included with `esphome.includes`.

## Consequences

ESPHome maintains the serial protocol, the queue and the TFT upload. Our code stays small. If we need something the component cannot do, we first try a lambda, and only then consider an external component in a new ADR.

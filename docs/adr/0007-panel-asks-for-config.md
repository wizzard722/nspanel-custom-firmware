# 0007. The panel asks for its configuration

- Status: Accepted
- Date: 2026-12-07

## Context

The panel keeps its slots in RAM and loses them on a restart. Twelve panels starting at once should not flood Home Assistant.

## Decision

The panel fires `boot`, then `config_request` 20 s later and every 60 s until the integration sends `config_done`. The integration answers each panel on its own.

## Consequences

A panel always recovers after a restart of itself or of Home Assistant. The integration needs a driver that answers (plan phase 2).

Changed by [ADR 0047](0047-keep-working-without-home-assistant.md): the panel keeps the last configuration in flash and asks
again each time Home Assistant connects.

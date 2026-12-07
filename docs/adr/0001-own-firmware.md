# 0001. Own firmware instead of NSPanel Easy

- Status: Accepted
- Date: 2026-12-07

## Context

NSPanel Easy is a large, well-made firmware (about 32,000 lines of YAML, 20,000 of C++, a 13,000-line blueprint). Following it means following its API and its release pace, and its screens are fixed by its HMI. We want screens and features of our own, set up from our own integration.

## Decision

We build our own firmware for the Sonoff NSPanel EU, from scratch, with only the pins, the NTC values and the fonts taken from NSPanel Easy (MIT).

## Consequences

We own the whole stack and can change any screen. We also own every bug: the hardware quirks NSPanel Easy solved (reparse mode, TFT upload, PSRAM pins) must be solved again, and we lean on its code as a reference. The NSPanel Pro is different hardware and out of scope.

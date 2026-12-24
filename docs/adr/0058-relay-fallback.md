# 0058. A hardware button switches its relay while Home Assistant is away

- Status: Accepted
- Date: 2026-12-24
- Extends [ADR 0047](0047-keep-working-without-home-assistant.md)

## Context

A hardware button switches its relay itself (`relayN_local`), or it controls something else through Home Assistant and
leaves the relay alone. In the second case the button does nothing while Home Assistant is away. The integration has a
switch per relay for that case, but the panel had no way to know it.

## Decision

- A new action `relay_fallback` with a yes or no per relay, off by default. `settings` gets no new fields: an action of
  ESPHome needs every field, so an older integration could not send it any more.
- The panel decides by its own `offline` (ADR 0047): Home Assistant is away, or it has not sent the configuration again yet.
- One press does one thing. When the relay takes over, no `hw_button` event is sent: just after a return Home Assistant
  could get it and switch the light as well.
- As with `relayN_local`, a long press does not switch, nor does the button of the thermostat's relay. While offline the bar on home
  follows the relay.
- It is kept in flash with the other settings, so it works after a restart without Home Assistant.

## Consequences

- The relay stays as it was left when Home Assistant returns. A smart lamp behind a relay that was switched off then has
  no power until the relay is on again.
- A connection that breaks without a goodbye is noticed after up to about 2.5 minutes; until then a press does nothing.
- After a firmware update it is off until Home Assistant has sent the configuration once, as everything that is kept.

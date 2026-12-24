# 0050. Dim a light by sliding on its tile

- Status: Accepted
- Date: 2026-12-24
- Extends the movements of [ADR 0046](0046-swipe-down-and-up.md)

## Context

Paul wants to make a light brighter by moving a finger up on its tile of a button page, and dimmer by moving it down.
There, up and down already open the settings and the thermostat.

## Decision

- Home Assistant says which slots dim, with their brightness (`slot_dim`). On those tiles up and down dim; everywhere
  else they work as before. Sideways still changes the page.
- The display follows the finger as the wheels of the timer do (ADR 0044): after 20 pixels, each 4 pixels is a step of
  2%. So 200 pixels, two thirds of the screen, is the whole range. The finger may leave the tile and drift to the side.
- The panel counts and shows the percentage on the tile at once. It sends the event `dim` at most every 250 ms, so a
  slow light network is not flooded, and always the last value.
- From 1%: sliding never turns a light off, a tap does that. Sliding up turns on a light that is off.
- The tile shows the chosen value until 2.5 seconds after the last step, so an older value from Home Assistant does not
  make it jump back.
- Without Home Assistant it does nothing, and the title says why, as for a tap.

## Consequences

- `slot_dim` and `dim` are new; without them nothing changes.
- On a page full of lights, the thermostat and the settings open from the top bar or between the tiles, or from home.

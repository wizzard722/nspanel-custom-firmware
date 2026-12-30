# 0036. A message queue with priority, and a doorbell message

- Status: Accepted
- Date: 2026-12-08
- Look changed by [ADR 0063](0063-message-page-with-a-ring.md)

## Context

Phase 4 asks for priority messages with confirmation and a doorbell popup (text and buttons first, no camera). Until
now a new message replaced the one shown, so an alarm could be replaced by a reminder, and a message had only OK.

## Decision

- The panel keeps up to 8 messages in a queue, sorted by priority (higher first), then by arrival. The first one is
  shown; its sound and its timeout start when it is shown, not when it arrives. A message with the same id replaces
  the earlier one (e.g. "washing machine done" sent twice).
- Closing a message (OK, its action button, timeout or `notify_clear`) reports `notify_closed` with its id and
  reason, then shows the next one or returns to the page it came from.
- A second, optional button carries an action label. Pressing it closes the message with reason `action`; the
  integration decides what it does (for the doorbell: open the door, or nothing).
- A `doorbell` level with its own chime and colour. No camera picture: the Nextion draws pictures too slowly.
- NSPanel Easy's `notification_show` stays, as an `info` message of priority 0, so RoomControl works unchanged.

## Consequences

- An alarm message cannot be pushed away by a lower one; a full queue drops the lowest, newest message.
- The integration offers one service for all panels and turns `notify_closed` into a Home Assistant event, so
  automations can react to OK or to the action button (integration side).

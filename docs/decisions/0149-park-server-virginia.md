# 0149: The Park server runs in northern Virginia, not Chicago

Replaces the region in [0147](0147-server-rooms.md). Everything else in 0147 stays.

On 2026-12-12 the first "on" from the GitHub button failed: Fly.io says its Chicago region (`ord`) "is deprecated and cannot have new resources provisioned", and suggests `iad` (Ashburn, northern Virginia). Adam chose `iad` the same day.

- `multiplayer/server/fly.toml` and `button.sh` use `iad`; the docs say Virginia.
- It is a little farther from the family than Chicago would have been (a few more milliseconds each way); nothing else changes. The app, its name, its IPv4 address and the room code service stay the same.

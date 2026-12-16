# 0166: Ornament Attack: hold A to keep throwing

Date: 2026-12-16 · Status: accepted (Adam) · Multiplayer version 30

## Why
Charly played the family update and said: "I feel like you should be able to hold down A to continuously shoot."

## Decision
- **Holding A throws again as soon as your snowball is gone.** A tap still throws once, as before.
- **Still one snowball in the air each**, with the same short wait after a throw. Holding A only saves pressing again, so the game is not easier and no rule changes. Snowman Defense already works this way.
- The how-to's first line is now "+: Move. Hold A: keep throwing" (Party Mode and endless).
- CPUs press A a few frames at a time, as before. Now a throw can come on any of those frames, not just the first, so a CPU may throw a frame or two sooner after its snowball is gone.
- `PARK_VERSION` goes to 30. The Volleyball (0167) and Ping Pong (0168) changes from the same playtest also use 30, and all three ship together.

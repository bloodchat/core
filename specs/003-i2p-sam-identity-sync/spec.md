# 003 · `pkg/i2p_relay` (I2P-Only Blind Relay), `ext-identity`, `ext-dm` & `ext-sync`

## Goal
Implement the **I2P-only blind relay module (`pkg/i2p_relay`)** over SAMv3.3 (`i2pd` / Java I2P) with zero hosted servers and zero clearnet leaks, alongside `ext-identity`, `ext-dm`, and `ext-sync` (`pkg/bsqlite`).

## Requirements
- `pkg/i2p_relay`: pure-Blood SAMv3.3 client (`127.0.0.1:7656` TCP / `7655` UDP) creating a primary session (`STYLE=MASTER`, which i2pd and Java I2P both accept) with `STREAM` + `DATAGRAM` subsessions, keeping it alive while idle, forwarding opaque PQ-encrypted envelopes, and composing cleanly with `pkg/p2p` (`DirectThenI2pRelay`, `I2pRelayOnly`, `DirectOnly`).
- `ext-identity` (`bc/identity/1`): first-launch `Ed25519 + X25519 + ML-KEM-768` + optional `.b32.i2p` relay destination keygen, `Argon2id` encrypted keystore, TOFU fingerprints, and router warmup status.
- `ext-dm` (`bc/dm/1`): direct 1:1 PQ sessions via `NodeId` (direct `pkg/p2p` or fallback through `pkg/i2p_relay`).
- `ext-sync` (`bc/sync/1`): encrypted `pkg/bsqlite` `service Store` backend and per-author monotonic sequence replay protection.

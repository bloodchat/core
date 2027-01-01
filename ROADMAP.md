# BloodChat Roadmap (Modular P2P + I2P Blind Relay)

This roadmap is structured for **[Colnera](https://colnera.com)** plan synchronization (`sync_plan`). Each milestone lives under [`specs/`](specs/) with its own `spec.md`, `plan.md`, and `tasks.md` containing explicit acceptance criteria (`Done when`), `Allowed paths`, and task dependencies (`Needs` / `Builds on`).

| Milestone | Directory | Scope | Tasks |
|---|---|---|---|
| **001** | [`specs/001-core-workspace/`](specs/001-core-workspace/) | `workspace.blood`, `service Crypto`, `Transport`, `Store`, `MemStore`, `Extension` trait | `T001`–`T003` |
| **002** | [`specs/002-pqnoise-transport/`](specs/002-pqnoise-transport/) | Wire stream + datagram codecs, Hybrid `PQNoise_XX` (`X25519 + ML-KEM-768`), `ExtensionRegistry`, **`pkg/p2p` direct P2P module** | `T004`–`T007` |
| **003** | [`specs/003-i2p-sam-identity-sync/`](specs/003-i2p-sam-identity-sync/) | **`pkg/i2p_relay` (I2P-only blind relay via SAMv3.3)**, `ext-identity`, `ext-dm`, `ext-sync` (`pkg/bsqlite`) | `T008`–`T011` |
| **004** | [`specs/004-rooms-directory-files/`](specs/004-rooms-directory-files/) | `ext-rooms` (invites, Merkle DAG, Sender Keys), set reconciliation, `ext-directory`, `ext-files`, `SimNet` + `pkg/verify` | `T012`–`T015` |
| **005** | [`specs/005-pq-media/`](specs/005-pq-media/) | `ext-media` (RFC 9605 `SFrame`, direct `pkg/p2p` HD audio/video datagrams, `pkg/audio` VAD, optional voice over `pkg/i2p_relay`) | `T016`–`T018` |
| **006** | [`specs/006-hardening-ffi-mls/`](specs/006-hardening-ffi-mls/) | `Crypto.Audited` (OpenSSL 3.5+ FFI), C-ABI (`bloodchat.h`), I2P relay leak audit, `PQ-MLS` (RFC 9420) | `T019`–`T022` |
| **007** | [`specs/007-room-keys/`](specs/007-room-keys/) | Room key delivery over 1:1 sessions: join by invite, revocation, catch-up. Comes before `T022` | `T024`–`T025` |

## Syncing to Colnera

1. Link this repository (`bloodchat/core`, default branch `main`) to your BloodChat project on [colnera.com](https://colnera.com).
2. Enable **"Allow manager agents to create tasks"** in Project Settings if syncing via MCP, then run `sync_plan` to import milestones `001`–`007` and tasks `T001`–`T025`.
3. Contributors (human or AI agent) follow [CONTRIBUTING.md](CONTRIBUTING.md) and [AGENTS.md](AGENTS.md).

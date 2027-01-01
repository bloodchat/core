# BloodChat Technical Research Whitepaper

**A Post-Quantum, End-to-End Encrypted, Modular P2P Communications Framework in Blood with an I2P-Only Blind Relay Layer**

**Version:** 0.6 (Modular P2P + I2P Blind Relay)  
**Date:** December 2026  
**Target Language:** [Blood](https://github.com/anomalyco/blood) (`v0.0.29+`)

---

## 1. Executive Summary

**BloodChat** is a sans-I/O, post-quantum peer-to-peer communications framework written in [Blood](https://github.com/anomalyco/blood). Its design cleanly separates three concerns:

1. **`bloodchat-core` (Microkernel):** Post-quantum `PQNoise_XX` (`X25519 + ML-KEM-768`, NIST FIPS 203), reliable ordered streams, unreliable low-latency datagrams, and the `ExtensionRegistry` protocol multiplexer.
2. **Modular Transport (`pkg/p2p` + `pkg/i2p_relay`):**
   - **`pkg/p2p`:** Standard modular direct P2P transport (TCP + UDP over `std.sys.Net` + `std.sys.Poll`) for lowest latency, direct LAN/WAN links, and full-speed `ext-media` audio/video.
   - **`pkg/i2p_relay` (I2P-Only Blind Relay):** Uses the decentralized **[I2P](https://geti2p.net/)** network (`SAMv3.3` via local `i2pd` or Java I2P) **exclusively as the blind relay layer**—eliminating hosted offshore VPS relays and Tor dependencies while providing zero-knowledge garlic-routed NAT traversal and IP privacy.
3. **Composable Extensions (`bloodchat-ext-*`):** Every higher-level feature (`ext-identity`, `ext-dm`, `ext-rooms`, `ext-directory`, `ext-sync`, `ext-files`, `ext-media`, and third-party protocols) is an opt-in module.

---

## 2. Modular Transport Layer

### 2.1 Direct P2P Module (`pkg/p2p`)
- Uses `linear struct PeerConn` over `std.sys.Net` (TCP `TCP_NODELAY` for reliable streams + UDP `Datagram` for unreliable frames) and `std.sys.Poll`.
- Delivers minimum latency (~10–40 ms) for direct peer connections, large file sync, and real-time `ext-media` HD audio/video.

### 2.2 I2P-Only Blind Relay Module (`pkg/i2p_relay`)
Rather than operating or trusting centralized VPS relays, BloodChat uses **I2P solely as its blind relay**:
- **Pure-Blood SAMv3.3 Client:** Talks only over loopback (`127.0.0.1:7656` TCP / `7655` UDP) to a local `i2pd` or Java I2P router.
- **SAMv3.3 `PRIMARY` + Subsessions:** Creates the session as `STYLE=MASTER`, the older name that both routers accept (i2pd refuses `PRIMARY`). Opens `STYLE=STREAM` (for relayed chat/sync/files) and `STYLE=DATAGRAM` (for relayed presence / low-bitrate voice) under one persistent `.b32.i2p` destination (`DEST GENERATE SIGNATURE_TYPE=7`).
- **Long-Lived Sessions:** Java I2P sends a `PING` after three idle minutes and ends the session, with all its streams, if no `PONG` follows within three more. An app runs `RelayBackend.keep_alive()` (or `SamLink.keep_alive`) as a task while it uses the relay. Calls fail with a clear error once the router has ended the session.
- **Strict Blindness:** Even though I2P already garlic-routes and encrypts tunnels (`NTCP2` / `SSU2`), `pkg/i2p_relay` only carries **already PQ-encrypted `bloodchat-core` envelopes**. I2P never sees plaintext, room IDs, or application payloads.
- **Zero Clearnet Leak Policy (When Running Relay-Only Mode):** `pkg/i2p_relay` refuses non-loopback SAM endpoints and never calls `std.sys.Dns` or external sockets.
- **Routing Policy (Configurable per App):**
  - `DirectThenI2pRelay`: Try `pkg/p2p` first; fall back automatically to `pkg/i2p_relay` if NAT-blocked.
  - `I2pRelayOnly`: Force all traffic through `pkg/i2p_relay` for maximum IP privacy (never dials peer IPs directly).
  - `DirectOnly`: Pure `pkg/p2p` (e.g., LAN / internal enterprise networks).

---

## 3. Microkernel Core (`bloodchat-core`)

### 3.1 Hybrid Post-Quantum `PQNoise_XX`
All peer sessions—whether over `pkg/p2p` or `pkg/i2p_relay`—run the same inner **Hybrid `PQNoise_XX`** handshake (`X25519 + ML-KEM-768 + ChaCha20-Poly1305 + BLAKE2s`):

```text
shared_secret = HKDF-BLAKE2s(salt, x25519_ss || mlkem768_ss, "bloodchat-pq-v1")
```

- **Overhead:** `ML-KEM-768` adds ~2.3 KB once per session (`1,184 B` pubkey + `1,088 B` ciphertext) and **0 extra bytes per message or media frame** after symmetric keys are established (`< 0.1 ms` CPU).
- **Identity binding** uses Ed25519 over `node_id || i2p_b32 || handshake_hash`. Both peers must supply a canonical I2P destination even on direct links. Each signature uses the running transcript hash immediately before its encrypted payload. See the [v1 handshake format](specs/002-pqnoise-transport/spec.md).

### 3.2 `Extension` Trait & Protocol Multiplexer
```blood
namespace bloodchat.core

pub trait Extension {
    fn protocol_id(self) -> str;
    fn on_peer_connected(mut self, peer: NodeId);
    fn on_stream_open(mut self, peer: NodeId, stream_id: StreamId);
    fn on_stream_data(mut self, peer: NodeId, stream_id: StreamId, data: [u8]);
    fn on_datagram(mut self, peer: NodeId, data: [u8]);
    fn on_tick(mut self, now_ns: u64);
}
```

---

## 4. Official Extensions

- **`ext-identity` (`bc/identity/1`):** Generates `Ed25519 + X25519 + ML-KEM-768` identity keys and I2P destination keys, encrypts them with `Argon2id + ChaCha20-Poly1305`, and verifies TOFU fingerprints.
- **`ext-dm` (`bc/dm/1`):** Direct 1:1 PQ sessions bind both the node ID and the canonical `.b32.i2p` destination, even when no relay is used.
- **`ext-rooms` (`bc/rooms/1`):**
  - **Private Rooms (Default):** Created locally and shared via signed invite URIs/QR codes (`bloodchat://join/...`). Invisible to relays and outsiders.
  - **Sharded Merkle DAG:** Per-room append-only DAG of signed, encrypted events; zero netsplit loss.
  - **`GroupCipher`:** v0.1 Ratcheted **Sender Keys** with instant epoch rotation on revocation; v0.2 **PQ-MLS (RFC 9420 TreeKEM + `X25519MLKEM768`)**.
- **`ext-directory` (`bc/directory/1`):** Opt-in public room discovery via signed directory feeds or index rooms.
- **`ext-sync` (`bc/sync/1`):** Offline catch-up via Bloom filter / Merkle prefix set reconciliation, backed by pluggable `service Store` (`pkg/bsqlite`, memory).
- **`ext-files` (`bc/files/1`):** Resumable, content-addressed (`BLAKE2b-256`) chunked E2EE file transfer over parallel streams.
- **`ext-media` (`bc/media/1`):** Codec-agnostic **`SFrame` (RFC 9605)** frame-level E2EE audio and video keyed from the room's PQ `GroupCipher`. Uses `pkg/p2p` unreliable datagrams for `<100 ms` HD audio/video (with Blood's zero-allocation `pkg/audio` VAD/resampler), and supports low-bitrate Opus/PTT fallback over `pkg/i2p_relay` datagrams.

---

## 5. `service Crypto` Boundary, C-ABI & Verification

Blood (`v0.0.29`) is pre-alpha and its pure-Blood cryptography (`std.crypto`) is **unaudited**:
- **`Crypto.PureBlood`:** Zero-dependency development and deterministic tests.
- **`Crypto.Audited`:** Production builds bind audited native libraries (**OpenSSL 3.5+** with native `X25519`, `ML-KEM-768`, `ML-DSA-65`, `ChaCha20-Poly1305`, or `libsodium + liboqs`) via Blood FFI.

Export & verification:
- **C ABI (`--emit cdylib --emit-header bloodchat.h`):** Caller-owned buffers and per-thread `bloodchat_last_trap_code()` safety for embedding in desktop/mobile apps.
- **Deterministic `SimNet`:** Tests both direct `pkg/p2p` (low latency) and `pkg/i2p_relay` (300–1000 ms latency, tunnel drops) from fixed seeds.
- **Property Fuzzing (`std.Tape`) + Model Checking (`pkg/verify`) + Clearnet-Leak Audit:** Proves zero panics, membership/revocation invariants, and zero clearnet leaks when running in `I2pRelayOnly` mode.

---

## 6. References

- **Blood Language:** [`anomalyco/blood`](https://github.com/anomalyco/blood) (`examples/c-host`, `std/sys/net.blood`, `pkg/audio/`, `pkg/bsqlite/`, `pkg/verify/`)
- **I2P & SAMv3.3:** [geti2p.net/en/docs/api/samv3](https://geti2p.net/en/docs/api/samv3), [`PurpleI2P/i2pd`](https://github.com/PurpleI2P/i2pd)
- **NIST Post-Quantum:** FIPS 203 (`ML-KEM`), FIPS 204 (`ML-DSA`)
- **Protocols:** Noise Protocol Framework, MLS ([RFC 9420](https://www.rfc-editor.org/rfc/rfc9420.html)), SFrame ([RFC 9605](https://www.rfc-editor.org/rfc/rfc9605.html))

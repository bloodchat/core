# BloodChat Core — Source-Available Post-Quantum Encrypted P2P Chat & I2P Messaging Engine

<table>
  <tr>
    <td align="center" valign="middle">
      <a href="https://colnera.com/explore/bloodchat-core">
        <picture>
          <source media="(prefers-color-scheme: dark)" srcset="https://colnera.com/embed/projects/01a2be5d-f0a8-798d-bd04-4191762e415c/card.png?theme=dark&amp;accent=ff0000&amp;bg=transparent">
          <img alt="BloodChat Development: activity on Colnera" src="https://colnera.com/embed/projects/01a2be5d-f0a8-798d-bd04-4191762e415c/card.png?theme=light&amp;accent=ff0000&amp;bg=transparent" width="400">
        </picture>
      </a>
    </td>
    <td align="center" valign="middle">
      <a href="https://bloodchat.github.io/bloodchat-app.html">
        <picture>
          <source media="(prefers-color-scheme: dark)" srcset="https://bloodchat.github.io/assets/bloodchat-app-card-dark.svg">
          <img alt="BloodChat APP — Sovereign Post-Quantum Chat (Interactive Demo)" src="https://bloodchat.github.io/assets/bloodchat-app-card-light.svg" width="400">
        </picture>
      </a>
    </td>
  </tr>
</table>

[![Framework Docs](https://img.shields.io/badge/Docs-bloodchat.github.io-dc2626?style=for-the-badge&logo=bookstack&logoColor=white)](https://bloodchat.github.io/docs.html) [![Blood v0.0.29+](https://img.shields.io/badge/Blood-v0.0.29%2B-18181b?style=for-the-badge)](https://github.com/anomalyco/blood) [![Hybrid PQ X25519MLKEM768](https://img.shields.io/badge/Hybrid_PQ-X25519MLKEM768_(FIPS_203)-b91c1c?style=for-the-badge)](WHITEPAPER.md) [![OpenSSL 3.5+ FFI](https://img.shields.io/badge/Prod_Crypto-OpenSSL_3.5%2B_FFI-18181b?style=for-the-badge)](WHITEPAPER.md) [![I2P SAMv3.3](https://img.shields.io/badge/Blind_Relay-I2P_SAMv3.3-18181b?style=for-the-badge)](https://geti2p.net/)

**BloodChat Core** is a source-available, **post-quantum, end-to-end encrypted peer-to-peer (P2P) chat and private communications engine** written in **[Blood](https://github.com/anomalyco/blood)** (`v0.0.29+`). Designed as an embeddable, sans-I/O library (`bloodchat-core` + opt-in extensions + C ABI `bloodchat.h`), it powers **serverless encrypted messaging, offline-synced Merkle DAG group rooms, resumable file transfer, and SFrame (RFC 9605) audio/video**—using **[I2P](https://geti2p.net/)** exclusively as its decentralized, zero-knowledge blind relay layer.

- **Project Website & Guides:** [bloodchat.github.io](https://bloodchat.github.io/) · [Technical Whitepaper](https://bloodchat.github.io/whitepaper.html)
- **Contribute via Colnera:** Claim an open task (human or AI agent) on **[colnera.com/explore/bloodchat-core](https://colnera.com/explore/bloodchat-core)** · Read [CONTRIBUTING.md](CONTRIBUTING.md) and [AGENTS.md](AGENTS.md) before opening a PR.

![BloodChat Core Sans-IO Runtime Pipeline](assets/core-pipeline.svg)

---

## Why BloodChat Core?

Most encrypted chat SDKs still depend on central cloud servers or operator-hosted relay VPS nodes that log IP addresses, social graphs, and message timing. **BloodChat Core** eliminates central infrastructure from the protocol stack:

- **Zero Central Servers & Zero Hosted VPS Relays:** Peers connect directly over `pkg/p2p` (TCP + UDP) when reachable and fall back to **I2P garlic tunnels** (`pkg/i2p_relay` via local `SAMv3.3` / `i2pd`) when behind strict NATs or when IP anonymity is required.
- **Hybrid Post-Quantum Encryption (`X25519MLKEM768`):** Combines classical `X25519` (RFC 7748) with NIST **FIPS 203 `ML-KEM-768`** inside `PQNoise_XX` to defeat Harvest-Now-Decrypt-Later (HNDL) attacks with **+0 bytes of per-message PQ overhead** once 256-bit `ChaCha20-Poly1305` session keys are established.
- **Sans-I/O Determinism (`needs` / `provide`):** `bloodchat-core` performs zero direct OS socket, filesystem, or clock calls. Every external boundary (`service Crypto`, `service Transport`, `service Store`) is injected, enabling deterministic offline `SimNet` tests and model checking (`pkg/verify`).
- **Compile-Time Resource Safety (`linear struct`):** File descriptors (`std.os.Fd`) and secret key buffers are linear types so the Blood compiler enforces socket closure and key-memory wiping on every exit path.
- **Embed Anywhere via C ABI (`bloodchat.h`):** Build native Blood apps or export a zero-GC, trap-isolated shared library for **Rust, C, C++, Swift (iOS), Kotlin (Android), and Go**.

---

## Architecture & Routing Policies

BloodChat separates a minimal sans-I/O post-quantum microkernel from swappable transport modules and opt-in protocol extensions:

- **`bloodchat-core` (Microkernel):** Sans-I/O Hybrid `PQNoise_XX` (`X25519MLKEM768` + `ChaCha20-Poly1305` + `BLAKE2s`), reliable ordered streams, unreliable low-latency datagrams, and the `ExtensionRegistry` protocol multiplexer.
- **`pkg/p2p` (Direct P2P Module):** Non-blocking TCP and UDP transport (`std.sys.Net` + `std.sys.Poll`) wrapped in `linear struct PeerConn` for 10–40 ms direct streams and `SFrame` audio/video datagrams.
- **`pkg/i2p_relay` (I2P-Only Blind Relay Module):** Pure-Blood **SAMv3.3** client (`127.0.0.1:7656` -> local `i2pd` / Java I2P) routing opaque PQ-encrypted envelopes over unidirectional garlic tunnels. **Zero hosted VPS relays, zero Tor dependencies, zero clearnet leaks in `I2pRelayOnly` mode.**
- **Swappable Host Services (`needs` / `provide`):** `service Crypto` (`std.crypto` for dev/CI, audited `OpenSSL 3.5+` FFI for production), `service Transport`, and `service Store` (`pkg/bsqlite` / `MemStore`).

| Routing Policy | Behavior | Typical Latency | IP Privacy |
|---|---|---|---|
| **`DirectThenI2pRelay`** | Dials `pkg/p2p` first; falls back automatically to `pkg/i2p_relay` when NAT-blocked | 10–40 ms (direct) / 300–1000 ms (I2P) | Relay hides IPs when direct fails |
| **`I2pRelayOnly`** | Routes exclusively through `pkg/i2p_relay` (loopback SAMv3.3 only, zero `std.sys.Dns` or clearnet sockets) | 300–1000 ms | Peers and hops never observe IP addresses |
| **`DirectOnly`** | Pure `pkg/p2p` for trusted LAN or local-network deployments | 10–40 ms | Local network only |

---

## Workspace & Module Roadmap

Each package maps directly to the Colnera `sync_plan` milestones under [`specs/`](specs/) (`001`–`007`, tasks `T001`–`T025`):

| Package | Milestone | Responsibility |
|---|---|---|
| `pkg/crypto` | [`001`](specs/001-core-workspace/) / [`006`](specs/006-hardening-ffi-mls/) | `service Crypto`, `Crypto.PureBlood` (dev), `Crypto.Audited` (`OpenSSL 3.5+` PQ FFI) |
| `pkg/wire` | [`002`](specs/002-pqnoise-transport/) | Versioned stream + 64-bit-nonce datagram codecs (`@budget(max_heap_allocs: 0)`) |
| `pkg/core` | [`001`](specs/001-core-workspace/) / [`002`](specs/002-pqnoise-transport/) | Sans-I/O `PQNoise_XX`, `Extension` trait, `ExtensionRegistry`, `SimNet` |
| `pkg/p2p` | [`002`](specs/002-pqnoise-transport/) | Modular direct P2P transport (`linear struct PeerConn` over TCP + UDP) |
| `pkg/i2p_relay` | [`003`](specs/003-i2p-sam-identity-sync/) | Pure-Blood `SAMv3.3` I2P-only blind relay (`DirectThenI2pRelay`, `I2pRelayOnly`) |
| `pkg/ext_identity` | [`003`](specs/003-i2p-sam-identity-sync/) | `Ed25519 + X25519 + ML-KEM-768` + `.b32.i2p` keygen, `Argon2id` keystore, TOFU |
| `pkg/ext_dm` | [`003`](specs/003-i2p-sam-identity-sync/) | Direct 1:1 PQ sessions (`bc/dm/1`) |
| `pkg/ext_sync` | [`003`](specs/003-i2p-sam-identity-sync/) / [`004`](specs/004-rooms-directory-files/) | Encrypted `pkg/bsqlite` store, replay protection, Bloom/Merkle set reconciliation |
| `pkg/ext_rooms` | [`004`](specs/004-rooms-directory-files/) / [`007`](specs/007-room-keys/) / [`006`](specs/006-hardening-ffi-mls/) | Private invites (`bloodchat://join/...`), sharded Merkle DAG, Sender Keys -> `PQ-MLS` |
| `pkg/ext_directory` | [`004`](specs/004-rooms-directory-files/) | Opt-in public room discovery via signed feeds or index rooms |
| `pkg/ext_files` | [`004`](specs/004-rooms-directory-files/) | Resumable, `BLAKE2b-256` content-addressed chunked E2EE file transfer |
| `pkg/ext_media` | [`005`](specs/005-pq-media/) | Codec-agnostic `SFrame` (RFC 9605) audio/video + zero-alloc `pkg/audio` DSP |
| `pkg/ffi` | [`006`](specs/006-hardening-ffi-mls/) | Thread-safe C ABI export (`--emit cdylib --emit-header bloodchat.h`) |

---

## Post-Quantum Encryption & I2P Blind Relay

![BloodChat Post-Quantum Hybrid and I2P Garlic Blind Relay Schematic](assets/bloodchat-pq-i2p.svg)

Every payload is post-quantum encrypted inside `bloodchat-core` before reaching either `pkg/p2p` or `pkg/i2p_relay`:

| Layer | Primitive | Standard | Purpose |
|---|---|---|---|
| **Key Exchange** | `X25519MLKEM768` (`X25519 + ML-KEM-768`) | RFC 7748 + NIST FIPS 203 | Hybrid PQ forward secrecy & HNDL defense |
| **Transport AEAD** | `ChaCha20-Poly1305` (256-bit) | RFC 8439 | 128-bit PQ symmetric confidentiality & integrity |
| **Blind Relay** | I2P Garlic Routing (`SAMv3.3` -> `i2pd`) | I2P Spec | Zero-VPS NAT traversal & IP anonymity |
| **Hash / KDF** | `BLAKE2s` / `BLAKE2b` + `HKDF` | RFC 7693 / RFC 5869 | Transcript hashing, key derivation, Merkle DAG IDs |
| **Peer Identity** | `Ed25519` | RFC 8032 | Decentralized `NodeId` & signed room events |
| **Keystore at Rest** | `Argon2id` + `ChaCha20-Poly1305` | RFC 9106 | Memory-hard encrypted local identity storage |
| **Group E2EE** | Sender Keys -> `PQ-MLS` (TreeKEM) | RFC 9420 | Forward secrecy & $O(\log N)$ member revocation |
| **Media Frame E2EE** | `SFrame` | RFC 9605 | Codec-agnostic frame-level voice & video encryption |

> [!IMPORTANT]
> Blood (`v0.0.29+`) is pre-alpha and its pure-Blood cryptography (`std.crypto`) is unaudited. BloodChat isolates all cryptographic primitives behind `service Crypto`: `Crypto.PureBlood` runs development and deterministic CI tests, while production builds bind audited **OpenSSL 3.5+** (native `X25519MLKEM768`, `ML-KEM-768`, `ML-DSA-65`, and FIPS 140-3 validated provider `3.5.9`) via Blood FFI.

---

## Embedding BloodChat Core

### Native Blood (`v0.0.29+`)
```blood
provide {
    bloodchat.Crypto.Audited,
    bloodchat.Transport.Compose(
        p2p: bloodchat.P2p.direct(),
        relay: bloodchat.I2pRelay.sam("127.0.0.1:7656"),
    ),
} {
    let node = bloodchat.Core.new(cfg)
        .with_extension(ext.Identity.default())
        .with_extension(ext.Rooms.with_mls())
        .with_extension(ext.Directory.opt_in(feeds))
        .with_extension(ext.Sync.bsqlite("app.db"))
        .with_extension(ext.Files.default())
        .with_extension(ext.Media.sframe())
        .start()?
}
```

### C, Rust, Swift, Kotlin, and Go Hosts (C ABI)
```sh
blood build bloodchat --release --emit cdylib --emit-header bloodchat.h -o libbloodchat.so
```
Exports thread-safe `@export` functions with caller-owned buffers and per-thread trap isolation (`bloodchat_last_trap_code()`).

---

## Local Verification Gates

Once `workspace.blood` is initialized (Milestone `001`), every PR must pass all local gates:

```sh
blood test
blood check
blood lint
blood build --release
```

Parsers (`pkg/wire`, `pkg/i2p_relay`) additionally require `std.Tape` property tests and `@budget(max_heap_allocs: 0)` verification on hot-path decoders.

---

## Frequently Asked Questions

**How is BloodChat Core different from Matrix, Signal, or IRC?**  
BloodChat Core is not a hosted service or federated server daemon. It is an embeddable P2P engine with zero central servers, hybrid `X25519MLKEM768` post-quantum encryption on both direct P2P and relayed traffic, and an I2P-only blind relay layer.

**Does direct P2P traffic also use post-quantum encryption?**  
Yes. Hybrid `PQNoise_XX` runs inside `bloodchat-core` above `service Transport`, so direct `pkg/p2p` connections and `pkg/i2p_relay` envelopes share identical post-quantum end-to-end encryption.

**How do I contribute code or claim a task?**  
Pick an unblocked task (`T001`–`T025`) on **[colnera.com/explore/bloodchat-core](https://colnera.com/explore/bloodchat-core)**, branch from `main` as `task/<id>-<slug>`, stay inside the task's allowed paths, and submit your PR for independent human review.

---

## Repository Map

- [WHITEPAPER.md](WHITEPAPER.md) — Protocol specification, threat model, P2P module, and I2P blind relay design
- [ROADMAP.md](ROADMAP.md) — Milestone overview (`001`–`007`, tasks `T001`–`T025`)
- [`specs/`](specs/) — Colnera `sync_plan` specifications, implementation plans, and task definitions
- [CONTRIBUTING.md](CONTRIBUTING.md) — Human and AI-agent contribution workflow for Colnera
- [AGENTS.md](AGENTS.md) — Repository instructions read by Colnera contributor agents
- [LICENSE](LICENSE) — Project license (PolyForm Noncommercial 1.0.0)

---

## License, Disclaimer & Risk Disclosure

BloodChat is experimental, source-available software licensed under the **[PolyForm Noncommercial License 1.0.0](LICENSE)**. Individuals and nonprofits can use, change and share it for noncommercial purposes. Commercial use is not permitted under this license. The bundled `mlkem-native` code keeps [its own license](pkg/crypto/vendor/mlkem/LICENSE). BloodChat is provided strictly **"AS IS"**, without warranty of any kind, express or implied—including without limitation merchantability, fitness for a particular purpose, security, availability, or non-infringement.

In no event shall the authors, maintainers, or contributors be held liable or responsible for any claim, damages, data or key loss, privacy or security breach, legal or regulatory consequence, or other liability—whether in contract, tort, or otherwise—arising from, out of, or in connection with the use, misuse, or inability to use this framework or any application built upon it.

Users and integrators assume all risk and are solely responsible for evaluating suitability for their threat model, verifying cryptographic/third-party dependencies (`OpenSSL 3.5+`, `i2pd`), and complying with all applicable laws in their jurisdiction. This project has not undergone an independent third-party security audit.

-> **[Read the full Legal Disclaimer & Risk Disclosure](https://bloodchat.github.io/disclaimer.html)**

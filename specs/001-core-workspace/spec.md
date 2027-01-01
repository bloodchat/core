# 001 · Core Workspace & Service Boundaries

## Goal
Establish the multi-package Blood workspace (`workspace.blood`) and define the core sans-I/O service interfaces (`Crypto`, `Transport`, `Store`, `Extension`) for BloodChat over I2P.

## Requirements
- Root `workspace.blood` pinning Blood `v0.0.29+` and declaring `pkg/crypto`, `pkg/wire`, `pkg/core`, `pkg/p2p`, `pkg/i2p_relay`, `pkg/ext_identity`, `pkg/ext_dm`, `pkg/ext_rooms`, `pkg/ext_directory`, `pkg/ext_sync`, `pkg/ext_files`, `pkg/ext_media`, and `pkg/ffi`.
- `service Crypto` exposing `random_bytes`, `x25519`, `mlkem768_{keygen,encap,decap}`, `sign`/`verify`, `aead_{seal,open}`, `blake2s`, `blake2b`, `hkdf`, and `argon2id`.
- `service Transport` exposing reliable stream + unreliable datagram hooks addressed by `PeerAddr` (`.b32.i2p` destination).
- `service Store` + `MemStore` and `Extension` trait (`protocol_id`, `on_peer_connected`, `on_stream_open`, `on_stream_data`, `on_datagram`, `on_tick`).

# Direct peer transport (`pkg/p2p`)

This module owns the direct TCP and UDP sockets for one authenticated peer session. It is the only package that opens peer sockets directly; the rest of the core remains sans-I/O.

## Responsibilities

- `PeerConn` is a linear struct over two non-blocking sockets (`std.os.Fd`), one TCP stream socket and one UDP datagram socket, plus one `std.sys.Poller`.
- `PeerConn.connect` dials non-blocking TCP, consumes a bound UDP socket, runs Hybrid `PQNoise_XX` (`X25519 + ML-KEM-768`) against a trusted expected identity, negotiates installed extensions, and returns a ready connection.
- `PeerConn.accept` waits for a non-blocking TCP connection, runs the responder handshake against the contact selected by the caller, negotiates extensions, and returns a ready connection. A caller that shares one listener between contacts must select the expected contact before accepting; the handshake intentionally does not discover or try a list of identities.
- `PeerConn.open_stream` allocates a locally owned stream id. Initiators use odd ids and responders use even ids, matching `ExtensionRegistry`. Incoming opens are dispatched with `accept_stream`.
- `PeerConn.send_stream` and `PeerConn.close_stream` carry reliable ordered events. `PeerConn.send_datagram` carries unreliable packets.
- `PeerConn.recv_next` waits for one authenticated event. It handles partial TCP reads, backpressure, timeouts, disconnects and malformed input without blocking the socket.
- `PeerConn.close` releases the poller, both sockets and the derived session keys. The `linear` type requires exactly one consuming call; failed handshakes cancel pending Noise state and wipe local private keys before returning.

Use `bind_udp` to obtain the bound, non-blocking UDP socket that `connect` or `accept` consumes. TCP peers exchange their UDP addresses out of band alongside the TCP endpoint.

## Direct wire envelope v1

This envelope is currently scoped to `pkg/p2p`. It was approved for T007, but it must be promoted to a shared direct/relay specification before `pkg/i2p_relay` adopts it.

All TCP traffic, including handshake flights, uses `bloodchat.wire.encode_stream` with suite `0xBC01` and a `u16` total length. UDP uses `bloodchat.wire.encode_datagram` with the same suite and an explicit `u64` nonce. Every inner envelope begins with version `1` and one kind byte:

| Kind | Body |
|---|---|
| Offer | `u16` count, then `u16`-length UTF-8 protocol ids (at most 64 ids, each 1–255 bytes) |
| Open | `u64` stream id, `u16`-length UTF-8 protocol id |
| Data | `u64` stream id, remaining bytes |
| Close | `u64` stream id |
| Datagram | `u16`-length UTF-8 protocol id, remaining bytes |

Each side sends an encrypted Offer after the handshake. Locally registered ids are retained when the remote set is applied with `ExtensionRegistry.negotiate`.

After the handshake, TCP payloads are AEAD ciphertexts. UDP ciphertexts are also AEAD ciphertexts inside the wire datagram frame. The two directional keys come from the existing Noise split. Nonces are `u32` lane (`1` TCP, `2` UDP) followed by a `u64` sequence; AAD is `bc/p2p/1 || handshake_hash || lane || sequence`. TCP sequences are implicit and strictly ordered. UDP sequences use the explicit wire nonce, a 64-packet replay window, and update that window only after authentication succeeds. Malformed, forged or replayed UDP packets are dropped without affecting the session, because anyone can send to the socket and networks duplicate packets. On TCP the same faults end the session.

An accepted local close is remembered for a bounded window so late data already in flight is ignored rather than delivered or treated as a new stream. A peer close clears the corresponding local close marker.

## Known limitations

- `Extension` has no close or peer-disconnect callback. The transport reports `StreamClosed` to its caller, and a peer disconnect becomes `P2pError.Disconnected`; extension handlers are not called for either event.
- `ExtensionRegistry` has one shared stream limit. Per-extension quotas need a registry API and are not enforced here.
- A UDP packet carries at most 65,507 bytes including framing and encryption overhead; larger datagrams fail with `TooLarge`.
- When a send times out its frame stays queued and must not be sent again. `open_stream` returns the new id in that case; check `has_pending` and call `flush`.
- The UDP path is intentionally unreliable: there are no acknowledgements or retransmissions. UDP packets are accepted only from the expected peer endpoint.
- Stream ids are never reused within one session. Opening more than `2^63` streams from one side fails with `StreamExhausted`.
- Both lanes share the two Noise keys and are separated by nonce lane and sequence. Do not reuse a `SecureChannel` for another endpoint or session.

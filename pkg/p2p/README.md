# Direct peer transport (`pkg/p2p`)

This module owns the direct TCP and UDP sockets for one authenticated peer session. It is the only package that opens peer sockets directly; the rest of the core remains sans-I/O.

## Responsibilities

- `PeerConn` is a linear struct over two non-blocking sockets (`std.os.Fd`), one TCP stream socket and one UDP datagram socket, plus two `std.sys.Poller`s: one watches both sockets for input, the other waits for room to send. `connect` and `accept` open the second one and use it for the handshake too. Waiting never opens another one, because on Windows each poller that is closed after an event keeps a local port busy for minutes.
- `PeerConn.connect` dials non-blocking TCP, consumes a bound UDP socket, runs Hybrid `PQNoise_XX` (`X25519 + ML-KEM-768`) against a trusted expected identity, negotiates installed extensions, and returns a ready connection.
- `PeerConn.accept` listens until a TCP connection proves in the responder handshake to be the contact selected by the caller, negotiates extensions, and returns a ready connection. Anyone else who connects is dropped (see [Accepting among strangers](#accepting-among-strangers)). A caller that shares one listener between contacts must select the expected contact before accepting; the handshake intentionally does not discover or try a list of identities.
- `PeerConn.open_stream` allocates a locally owned stream id. Initiators use odd ids and responders use even ids, matching `ExtensionRegistry`. Incoming opens are dispatched with `accept_stream`.
- `PeerConn.send_stream` and `PeerConn.close_stream` carry reliable ordered events. `PeerConn.send_datagram` carries unreliable packets.
- `connect` and `accept` fail with `WrongPeer`, before any network traffic, when the `ExtensionRegistry` was made for another peer than `expected`. Otherwise handlers would attribute messages to the wrong contact.
- `PeerConn.recv_next` waits for one authenticated event. It handles partial TCP reads, backpressure, timeouts, disconnects and malformed input without blocking the socket. When streams and datagrams both keep coming, it delivers them in turn.
- Messages that arrived before the peer closed or reset the connection are delivered first; then `recv_next` fails with `Disconnected`. This also holds after a failed send: every later send fails with `Failed`, but keep calling `recv_next` until it fails to get what had already arrived. Malformed or forged TCP input still ends the session at once.
- Timeouts are in nanoseconds. Any value is valid; one that reaches past the end of the clock means no deadline. A send that has to wait ends with `Timeout` at its limit, even if the peer still reads a little at a time or has ended its own side.
- Cancelling the task scope ends a waiting `connect`, `accept`, send, `flush` or `recv_next` with `Io` at once, whatever the peer does. `connect` and `accept` release everything as on any failure. A `PeerConn` stays usable: a send that was cut short is still queued, as after a timeout, and the caller must still close the connection. `open_stream` returns the id of a stream that was queued. In a `defer` a cancelled scope has no effect, so a `flush` there keeps its timeout.
- `PeerConn.close` releases both pollers, both sockets and the derived session keys. The `linear` type requires exactly one consuming call; failed handshakes cancel pending Noise state and wipe local private keys before returning.

Use `bind_udp` to obtain the bound, non-blocking UDP socket that `connect` or `accept` consumes. TCP peers exchange their UDP addresses out of band alongside the TCP endpoint.

## Hidden mode is the caller's job

`connect`, `accept` and `bind_udp` use the clearnet addresses they are given and show this device's IP address to the other side. They don't know the routing policy. Under `I2pRelayOnly` the caller must not call any of them; use `pkg/i2p_relay` instead. Nothing in this package would stop or report such a call.

## Accepting among strangers

Anyone who can reach the listener can connect, so `accept` treats every connection as a stranger until it has passed the handshake with the expected identity.

- Up to 16 handshakes run side by side, so a silent or slow connection doesn't hold up the others. Each can only make this side buffer one handshake message.
- A connection that sends something invalid, hangs up or has another identity is dropped, and `accept` goes on listening.
- When all 16 places are taken and another connection is waiting, the oldest one is replaced once it has had one second, or a quarter of the timeout if that is shorter. Without that pressure a slow peer can use the whole timeout.
- At the deadline `accept` fails with `Timeout`. If a connection had sent a valid hello and was then dropped, it fails with the reason for the last of those instead: `Disconnected` if it hung up or its connection broke, `Handshake(Authentication)` for another identity or any other fault.
- Local faults end `accept` at once: `Io` for a failing listener or poller, a `listener` that is not a listening TCP socket, a lack of descriptors or memory, or a cancelled task scope, `Handshake(BadKey)` when the signing key doesn't belong to the local identity, and `Handshake(CryptoUnavailable)`. So does any error after the expected peer was authenticated.
- `accept` makes the listener non-blocking and leaves it so.

A flood of connections can still fill the listener's backlog or keep all places busy until the deadline. Limit that outside this package, for example with a firewall.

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

After the handshake, TCP payloads are AEAD ciphertexts. UDP ciphertexts are also AEAD ciphertexts inside the wire datagram frame. The two directional keys come from the existing Noise split. Nonces are `u32` lane (`1` TCP, `2` UDP) followed by a `u64` sequence; AAD is `bc/p2p/1 || handshake_hash || lane || sequence`. TCP sequences are implicit and strictly ordered. UDP sequences use the explicit wire nonce, a 64-packet replay window, and update that window only after authentication succeeds. Malformed, forged or replayed UDP packets are dropped without affecting the session, because anyone can send to the socket and networks duplicate packets. Single UDP receive errors are treated the same way. After 8 in a row the UDP socket is left alone for 20 ms, while TCP goes on. After 400 in a row, which takes about a second, `recv_next` delivers the stream messages that are waiting and then ends the session with `Io`; errors that the network can cause, such as a closed port at the peer, never do that. On Windows neither does `EIO`, because Blood reports unknown network errors that way. On TCP the same faults end the session.

Each side opens its stream ids in increasing order; gaps are allowed. Late data or a late close for any id that was already used is ignored, however long ago the stream closed. Data for an id that was never opened, or opening a used id again, ends the session. When both sides close a stream at the same time, the peer's close is still reported as `StreamClosed` for the 256 most recent local closes.

Both sides' streams count against one limit in the `ExtensionRegistry`, so opens that cross on the wire can exceed it. The receiver then refuses only the extra stream: it answers with an ordinary Close, ignores what was sent on that stream, and reports nothing to its own caller. The opener sees `StreamClosed`. The id counts as used. A peer that keeps opening streams without reading the refusals ends the session with `StreamLimit` once 2,048 of them (60 KiB) are waiting to be sent.

## Known limitations

- Windows discards unread data when a connection is reset. `close` therefore reads and drops up to 1 MiB of input that already arrived, which avoids most resets. A peer that crashes, or data that arrives after the close, can still cause one.
- `Extension` has no close or peer-disconnect callback. The transport reports `StreamClosed` to its caller, and a peer disconnect becomes `P2pError.Disconnected`; extension handlers are not called for either event.
- `ExtensionRegistry` has one shared stream limit. Per-extension quotas need a registry API and are not enforced here.
- A UDP packet carries at most 65,507 bytes including framing and encryption overhead; larger datagrams fail with `TooLarge`.
- When a send times out or is cancelled its frame stays queued and must not be sent again. `open_stream` returns the new id in that case; check `has_pending` and call `flush`. Refusals are the exception: `recv_next` sends them itself, with everything queued before them.
- If `close_stream` fails because nothing can be sent any more, the stream stays open, so that data which has already arrived is still delivered.
- The UDP path is intentionally unreliable: there are no acknowledgements or retransmissions. UDP packets are accepted only from the expected peer endpoint.
- Stream ids are never reused within one session. Opening more than `2^63` streams from one side fails with `StreamExhausted`.
- Both lanes share the two Noise keys and are separated by nonce lane and sequence. Do not reuse a `SecureChannel` for another endpoint or session.

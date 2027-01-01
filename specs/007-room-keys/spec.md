# 007 · Room Key Delivery

## Goal
Let people join and use a private room in a real app: every member gets the room key for the current epoch over an encrypted 1:1 session, and nobody else does.

## Why now
`GroupCipher` takes `epoch_secret` as an argument, and nothing in the workspace creates or sends it. The tests hand the same secret to every member. Until it is delivered, rooms, room voice and room video can't work between two devices. PQ-MLS (`T022`) doesn't block this: Sender Keys with one pairwise delivery per member is enough for small and medium rooms.

## Requirements
- **Key source:** the room creator makes a fresh random 32-byte secret through `service Crypto` for the first epoch and for every join and revocation. It is never derived from an earlier secret.
- **Delivery:** the secret travels only inside a `bc/dm/1` session, as a versioned message that names the room, the epoch and the active members.
- **Acceptance:** a member accepts a key only from the room's creator, as authenticated by the 1:1 session and bound to the creator's Ed25519 room key. A wrong room, an epoch that isn't newer, a member list without the recipient, or a second, different key for the same epoch is refused without changing state.
- **Joining:** the joiner presents the invite and its public identity to the creator. The creator checks the signature, room, expiry and single use, proves through the handshake that the joiner owns that identity, and only then admits it. An invite shown by an unauthenticated peer admits nobody.
- **First contact:** `dm_handshake_accept` needs the peer's identity in advance, and an invite doesn't carry the joiner's. The message that announces it must be bounded in size and count, and costs the creator no key operation before the invite has been verified.
- **Revocation:** the new secret goes to the remaining members only.
- **Missed keys:** a member that was offline asks for what it lacks. The creator resends only epochs in which that member was active, at most `MAX_ARCHIVED_EPOCHS` back.
- **Media:** `ext_media` gets a separate secret derived from the epoch secret with its own label. The raw epoch secret doesn't leave `GroupCipher`.
- **Cleanup:** secrets are wiped after use and on every failure path, and don't appear in errors or logs.

## Limits of this version
- Only the creator hands out keys. While the creator is offline, nobody can join or be revoked; existing members keep talking.
- Each join or revocation costs one message per member. `T022` is meant to improve that for large rooms.

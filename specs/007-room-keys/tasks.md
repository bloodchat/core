# Tasks · 007 Room Key Delivery

## [x] T024 · Room key and join messages in `ext-rooms`
- **Builds on:** `T012`, `T016`
- **Allowed paths:** `pkg/ext_rooms/**`, `pkg/ext_media/**`
- **Done when:** The creator can admit a joiner from a valid invite and produce one key message per active member; recipients install it and decrypt each other's events. Tests show that a wrong sender, room, epoch or member list, a conflicting key for a known epoch, a reused or expired invite, and truncated or random input are refused without changing state; that the decoder's allocations are bounded; and that `ext_media` uses a separately derived secret.

## [x] T025 · Room join, revocation and catch-up between separate peers
- **Needs:** `T024`
- **Builds on:** `T010`, `T013`
- **Allowed paths:** `pkg/ext_rooms/*_tests.blood`, `pkg/ext_rooms/package.blood`, `pkg/ext_dm/*_tests.blood`, `pkg/i2p_relay/*_tests.blood`
- **Done when:** Peers that share no secret in the test setup create a room, join by invite and exchange messages, with every key sent through a real `bc/dm/1` session. A revoked member gets no new key and can't read later messages; a member that missed two key changes catches up; a joiner can't read earlier messages. The same flow passes over the simulated I2P router with no clearnet access.

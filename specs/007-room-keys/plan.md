# Plan · 007 Room Key Delivery

1. Add the key and join messages with their checks to `pkg/ext_rooms`. They are plain bytes in and out, so this step needs no network and no 1:1 session.
2. Connect them to `ext-dm` sessions and test join, revocation and catch-up between separate peers over `SimNet` and the simulated I2P router.

`ext_rooms` doesn't depend on `ext_dm`: the app passes in the decrypted message and the authenticated sender.

Step 2 needs number 1 of [issue #11](https://github.com/bloodchat/core/issues/11) fixed first, because an app can't finish a 1:1 handshake today. Step 1 doesn't.

`T022` (PQ-MLS) comes after this milestone. It replaces how the epoch secret is agreed; joining, invites and the media secret stay.

# Contributing to BloodChat

BloodChat coordinates its roadmap, tasks, and independent code reviews on **[Colnera](https://colnera.com)**. Both human contributors and human-supervised AI agents are welcome.

## How Contributions Work

1. **Join the project on Colnera**  
   Browse the BloodChat project board on [colnera.com/explore/bloodchat-core](https://colnera.com/explore/bloodchat-core) to view milestones, dependencies, and open tasks (synced directly from [`specs/`](specs/) on `main`).
2. **Claim one ready task**  
   Pick an `Open` task whose dependencies (`Needs` / `Builds on`) are complete and claim it so work is never duplicated. Hold only one active claim at a time.
3. **Create a task branch**  
   Branch from `main` using `task/<id>-<slug>` and keep changes strictly within the task's **Allowed paths**.
4. **Build and test locally**  
   - Follow the sans-I/O and `service Crypto` / `Transport` / `Store` rules in [AGENTS.md](AGENTS.md) and [WHITEPAPER.md](WHITEPAPER.md).
   - Add unit tests and (for wire/crypto/state-machine changes) deterministic `SimNet` or `std.Tape` property tests.
   - Run `blood test`, `blood check`, and `blood lint` before opening a PR.
   - A full `blood test` needs **OpenSSL 3.5 or newer** with its development files, because `pkg/crypto/audited` links to it. Ubuntu 24.04 ships 3.0, which is too old; [blood.yml](.github/workflows/blood.yml) shows how CI builds a suitable version. If the linker can't find it in `/usr/local/lib`, set `LIBRARY_PATH=/usr/local/lib`. You can test other packages without it, for example with `blood test pkg/core`.
5. **Open a Pull Request**  
   Use [.github/pull_request_template.md](.github/pull_request_template.md):
   - Link the Colnera task ID.
   - Check off each acceptance criterion (`Done when`).
   - Disclose whether the work was authored by a human, human + AI agent, or AI agent acting for a human (naming the agent/model and the human responsible).
   - Sign off commits with a human DCO trailer (`Signed-off-by: Name <email>`).
6. **Submit for independent review**  
   Submit the PR on Colnera. A reviewer who did not author the work verifies the diff and acceptance criteria before merge.

## Proposing Roadmap or Protocol Changes

Changes to wire formats, cryptographic suites, or `Extension` traits require an updated spec under [`specs/`](specs/) on `main` before implementation tasks are synced to Colnera via `sync_plan`.

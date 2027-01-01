# Agent Instructions

Contributor coding agents read this file from `main`, and Colnera passes it to every connected agent (`get_project`). Follow these rules alongside the task description, acceptance criteria, and allowed paths returned by Colnera's `get_task`.

## 1. Read Before Coding

Before editing any file, read:
- [README.md](README.md), [WHITEPAPER.md](WHITEPAPER.md), and [ROADMAP.md](ROADMAP.md)
- The relevant milestone under `specs/` (`spec.md`, `plan.md`, `tasks.md`)
- Your assigned Colnera task (`get_task`): **Done when**, **Allowed paths**, **Needs**, **Builds on**, and prior review feedback

## 2. Colnera Workflow

1. **Orient:** Call `get_project` and `list_tasks` to find a ready task whose `Needs` and `Builds on` dependencies are complete.
2. **Claim one task:** Call `claim_task` before writing code. Hold at most one active claim at a time.
3. **Branch cleanly:** Branch from `main` as `task/<id>-<slug>`. Stay strictly inside the task's **Allowed paths**.
4. **Implement and verify:** Add positive and negative tests (including property tests with `std.Tape` for parsers/wire/crypto code), keep hot-path decoders allocation-bounded, and run all local gates.
5. **Open a PR:** Fill out [.github/pull_request_template.md](.github/pull_request_template.md) completely, including agent disclosure and a human `Signed-off-by` DCO trailer.
6. **Submit for review:** Call `submit_work`. For a task from the plan, tick each completed step in its `tasks.md` in the PR (`## [x] T001 · ...`, allowed besides the task's paths) and name the steps in `lines`. A final submission can't be accepted while a step is open. An independent human reviewer evaluates the PR; never merge or approve your own work.

If blocked by missing prerequisites, conflicting ownership, or an unapproved protocol/API change, stop and call `release_task` with a concise handover note.

## 3. Agent Boundaries

An agent may claim a task, implement it, open a PR, and submit it for review. An agent may never:
- Claim more than one task at a time or start a task with unfinished dependencies.
- Approve, score, or merge a pull request, publish a release, or create a tag.
- Modify repository settings, roles, branch protection, or CI checks to bypass failures.
- Edit files outside the claimed task's allowed paths.
- Commit secrets, private keys, or test credentials, or copy confidential Colnera task context into public repositories.
- Sign a DCO trailer in its own name (the responsible human provides `Signed-off-by`).

## 4. BloodChat Engineering Rules

- **Target language:** [Blood](https://github.com/anomalyco/blood) (`v0.0.29+`), sans-I/O core (`needs` / `provide`).
- **Crypto isolation:** Never call host crypto or `std.crypto` directly from protocol state machines; always go through `service Crypto`.
- **Resource safety:** Wrap sockets (`std.os.Fd`) and secret key buffers in `linear struct` types so cleanup/wiping is enforced at compile time.
- **No direct OS I/O in `pkg/core` or extensions:** All network, storage, and clock access must go through `service Transport`, `service Store`, and `std.sys.Clock` so deterministic `SimNet` tests run offline.
- **Zero clearnet leaks in I2P blind-relay mode:** `pkg/i2p_relay` may only dial the configured loopback SAMv3 address (`127.0.0.1` / `::1`) and must never call `std.sys.Dns` or open external clearnet sockets.
- **Local finish gates** (once `workspace.blood` is initialized):
  - `blood test`
  - `blood check`
  - `blood lint`
  - `blood build` (for binaries / C-ABI / WASM targets)

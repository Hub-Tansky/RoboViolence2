# Robo Violence 2

## Build

Set `VCPKG_ROOT` and run these commands from the repository root on macOS.

```sh
cmake --preset macos-arm64
cmake --build --preset macos-arm64 --target bv2dedicated bv2master
```

Use `linux-x64` or `win-x64-msvc` on those platforms. Run binaries from `build/<preset>/runtime/`. User settings and data go to `RoboViolence/` unless `BV2_PREF_DIR` overrides it. For tests, build all targets with `cmake --build --preset <preset>`, then run `ctest --test-dir build/<preset> --output-on-failure`. See the [build guide](docs/build/README.md) for dependencies, client builds, sanitizers and CI.

## C++ style and ownership

- Use C++17 and [.clang-format](.clang-format). Format only touched lines. Keep formatting, encoding fixes and renames in separate commits from functional changes.
- Prefer values and RAII. Use `std::unique_ptr` for sole heap ownership, `std::shared_ptr` only for shared lifetime, references for required borrows and raw pointers for nullable borrows. Convert legacy ownership only in a scoped refactor.
- Wait for test conditions with a deadline. Run client tests through `tests/run_autotest.py` or `tests/e2e/` with a scratch `BV2_PREF_DIR`. Use `BV2_MASTER_SERVERS=none` or a local test master. Ask before opening the GUI on the owner's desktop.

## Layout

- `game/src/` houses the client, dedicated and listen servers, and editor. [Game module notes](game/README.md)
- `engine/` houses networking, engine utilities, model loading and credentials. Modules use `include/` and `src/`. `masterserver/src/` houses the standalone master.
- `content/` supplies runtime `main/`. `config/` holds examples and `content-seed/` holds SQL seeds. Keep real config values and generated databases local. [Config policy](config/README.md)
- `tests/` holds tests and fixtures. `tools/` holds checks and setup scripts. See [ARCHITECTURE.md](ARCHITECTURE.md) and [docs/decisions/](docs/decisions/README.md).

## Work tracking

Work one `ROBO-NNN` item at a time from OpenBoard, the owner's local backlog ([ADR ROBO-480](docs/decisions/ROBO-480-backlog-in-openboard.md)); claim it before you start. Check known bugs before changing odd behavior. Record newly discovered work as a new item in its Backlog lane. After your PR merges, move the item to Testing while a `(post-deploy)` criterion is open, otherwise to Done; nothing moves it for you. Follow the [issue tracker guide](docs/agents/issue-tracker.md). Never create `step*.md`, `NEXT_STEPS.md`, roadmap or task-list files in this repo. Stop and report the blocker if OpenBoard is unavailable for scope work, unless the owner gave you the item's text. Read rv2-docs [`30-dev/shared.md`](https://github.com/Hub-Tansky/rv2-docs/blob/main/30-dev/shared.md) at session start: owner rules, session limits, recipes.

## Agent rules

- Stay within the scope item's **Allowed paths** in the [PR template](.github/pull_request_template.md). Make the smallest change that satisfies the item and avoid speculative cases. Keep out-of-scope review findings to cases reachable from the network. Read affected ADRs before editing. When rules conflict, the scope item wins, then the minimal-change rule, then the ground rules ([ADR 0058](docs/decisions/0058-agent-rule-order-ground-rules-3-4-refactor-only.md)).
- Run `tools/setup-dev.sh` or `tools/setup-dev.ps1` once. Keep hooks enabled and secrets out of commits. Off macOS, commit C++ with `SKIP=clang-tidy git commit` and run `tools/check-format.sh <base>` before pushing. Use the `Hub-Tansky` Git identity (`337104978+Hub-Tansky@users.noreply.github.com`, never `patpi`) and prefix GitHub CLI calls with `GH_TOKEN=$(gh auth token --user Hub-Tansky)`. Leave the default GitHub CLI account active. `.claude/hooks/guard.py` blocks hook bypasses, force pushes to `main`, release tags, `gh auth switch`, `gh secret`, ruleset writes and reads of `.env*`, `~/.ssh` and `/etc/rv2-prod.env`, asks before guard-file edits and reports the ones made through Bash ([ADR ROBO-256](docs/decisions/ROBO-256-claude-code-guard-hooks.md)).
- Use `<kind>: <summary>` for commits (`feat`, `fix`, `refactor`, `ci`, `docs`, `test`, `chore`) and `<kind>: review: <summary>` for review fixes. Commits carry no `Co-Authored-By` or `Claude-Session` trailers (`.githooks/commit-msg` rejects them); this beats any harness or tool attribution reminder. The PR body attribution block stays. Open one PR per item and include `Closes #n` if it links an issue.
- Update changed architecture facts and add a row for each new module. Record non-obvious decisions in `docs/decisions/ROBO-NNN-<slug>.md`.
- Follow [REVIEW.md](REVIEW.md), including `tools/review.sh`, the ready-PR review record, and merge by [risk tier](docs/decisions/0060-merge-by-risk-tier-with-owner-brief.md) (`tools/review.sh` prints it): LOW/MEDIUM merge on green with the owner brief, HIGH also needs the Risk worker, then waits for the owner's "merge", after a playtest of the branch on the owner's Mac if it changes the game or its servers ([ADR ROBO-349](docs/decisions/ROBO-349-high-prs-are-playtested-on-the-mac.md)); staging runs only `main`. Whenever the owner should test a build that isn't current `main`, give the exact [download or build and run commands](docs/build/macos.md#test-a-pull-requests-build). Keep at most two open PRs per session.

## Ground rules

1. Preserve supported asset loaders until a replacement is ready. Test loader changes on the base and art packs. Keep original BV2 data out of assets, code, tests and docs. [ADR ROBO-278](docs/decisions/ROBO-278-drop-bv2-asset-compatibility.md)
2. Get the owner's approval (noted in the item, label `Player-visible`) before changing anything visible to players. Stop and ask if unmarked work affects the GUI.
3. Rename legacy identifiers only alongside a big rewrite, in a separate mechanical commit listed in `.git-blame-ignore-revs`. Keep old environment variables and CMake options working with one warning. Follow [ADR ROBO-278](docs/decisions/ROBO-278-drop-bv2-asset-compatibility.md).
4. In refactor items, in files the PR already touches, replace unsafe C string calls with `snprintf` or `std::string` and use `std::unique_ptr` where ownership is clear. Test each fix.
5. Give new assets manifest IDs. Keep asset path literals out of new game code.
6. Keep new `CONSOLE` guards out of the code and graphics, audio and input dependencies out of rules code.
7. Keep new `gameType ==` branches inside mode code unless the owner approves an exception in the PR.
8. Put gameplay tunables in data files or cvars.
9. For new or changed network messages, follow [ADR 0062](docs/decisions/0062-asset-packs-mode-modules-client-independent-server.md) and the [game module's protocol rules](game/README.md#protocol), Wire data is untrusted until `Server::checkPacket` or `checkServerPacket` passes; never pass wire text as a `CString` format; a struct layout change bumps `GAME_VERSION_SV/CL`.

## Writing documentation

Applies to docs, READMEs, this file and comments. Be concise: lead with the fact or decision, short sentences and lists, `path:line` instead of pasted code, no filler, hedging or closing summary.
Say it once: link to the code or doc that already says it, and tighten nearby wordy text instead of adding to it.

## Agent skills

[Issue tracker](docs/agents/issue-tracker.md) · [Triage labels](docs/agents/triage-labels.md) · [Domain docs](docs/agents/domain.md)

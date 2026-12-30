# Building and running Robo Violence 2

Pick your OS: [macOS](macos.md), [Linux](linux.md), [Windows](windows.md). Each guide covers building from source and running a downloaded package.

## Download or build

- **Download:** every CI run of the `build` workflow on GitHub, and of `macos` for the macOS package (Actions → the workflow → a green run → Artifacts; you need to be signed in to GitHub, and artifacts expire after 90 days) publishes one package per OS: `roboviolence2-win-x64-msvc.zip`, `roboviolence2-linux-x64.tar.gz` and `roboviolence2-macos-arm64.zip` (not on PRs, [ADR ROBO-268](../decisions/ROBO-268-macos-builds-on-main-and-nightly.md); a tag's is in its `build` run). Each holds one folder with the client, `roboviolence-server`, `roboviolence-master`, `main/`, `master.db`, `web.db`, run scripts and licences; Windows also gets `-setup.exe`, macOS a `.dmg`, Linux a `.deb` (client and `roboviolence-server` only, [ADR 0031](../decisions/0031-linux-deb-package.md)). Tagged releases (`v*`) publish the installer, the `.dmg` (only the app, [ADR 0030](../decisions/0030-app-icon-and-dmg-layout.md)), the macOS and Linux packages, the `.deb` and the source on the [releases page](https://github.com/Hub-Tansky/RoboViolence2/releases) ([ADR 0020](../decisions/0020-package-and-release-format.md)). Packages are Release builds and start fullscreen; the presets are Debug and start windowed; `<preset>-release` (e.g. `macos-arm64-release`) builds what the packages ship. The builds are unsigned; each guide says how to get past the OS warning.
- **Build:** CMake 3.25+, Ninja, Python 3 and vcpkg. The first build is slow because vcpkg compiles SDL3, miniaudio and SQLite; later builds reuse them.
- **Version on the main menu:** `-DBV2_VERSION=<version>` sets it (default `0.0.0-dev`; a leading `v` is removed). The `BV2_VERSION` environment variable counts only on the first configure ([ADR 0046](../decisions/0046-main-menu-shows-release-version-from-tag.md)).

## Local checks

Run `tools/setup-dev.sh` (or `tools/setup-dev.ps1` on Windows) once to activate the repository hooks. The clang-tidy hook uses the compile database from `cmake --preset macos-arm64`. On other platforms, use `SKIP=clang-tidy` for commits that touch C++. See [ADR 0045](../decisions/0045-cpp-lint-pre-commit-on-changed-lines.md). Commits that touch Python, shell or workflow files run ruff, shellcheck and actionlint on the changed lines ([ADR ROBO-351](../decisions/ROBO-351-lint-python-shell-workflows-on-changed-lines.md)).

Warnings are errors on targets that call `bv2_target_strict` (`CMakeLists.txt:99`); add a target once it builds without warnings.

## Game data

- The game plays on the base pack (generated placeholders and the game's own maps, built from this repository) with the game's art pack on top. The original BaboViolent 2 data is unsupported ([ADR ROBO-278](../decisions/ROBO-278-drop-bv2-asset-compatibility.md)).
- `--pack <name or folder>` or `BV2_DATA_DIR` stacks a theme pack over the art pack (a name in `packs/` in the user folder, a folder, or its `main/`); the client refuses one that fails `tools/check-pack.py`'s rules, with a log line ([ADR ROBO-280](../decisions/ROBO-280-theme-pack-over-the-art-pack.md)). An old `data-dir.txt` in the user folder is ignored.
- The client also downloads the game's own art pack (proprietary, [Hub-Tansky/rv2-art](https://github.com/Hub-Tansky/rv2-art)) in the background into `assets/` in the user folder and stacks it over the base pack ([ADR ROBO-260](../decisions/ROBO-260-art-pack-downloads-beside-the-gpl-game.md)). `--no-art-download` turns it off and is remembered, `--placeholders` skips it for one run.
- **Assets at build time** ([ADR ROBO-261](../decisions/ROBO-261-build-option-fetches-game-assets.md)): the configure step fetches packs into `build/<preset>/runtime/packs/`, which a game run from the build tree stacks like the client's own downloads (placeholders < robo_art < theme pack < url), so a source build needs no first-run download. `-DRV2_ASSETS=` takes a list:
  - `robo_art` (default; `none` when the `CI` variable is set): the pinned art pack, checked against its SHA-256.
  - `url` with `-DRV2_ASSETS_URL=<https URL of a .tar.gz or .zip>`: any pack holding `main/pack.tsv` that passes `tools/check-pack.py`; it has no hash pin, and a warning says so.
  - `none`: no network access at all (distro and CI builds).
  - `url` needs Python 3: `tools/safe-extract.py` unpacks it, refusing members that would land outside the folder.
  - Combine with a list, e.g. `-DRV2_ASSETS="robo_art;url"`. A failed or offline download warns and keeps the placeholders; downloads are cached in `RV2_ASSETS_CACHE` (outside the build tree), so a clean build doesn't download again. `--placeholders` (every test) leaves these packs out. They are never installed or packaged: `cmake --install` (and so the `.deb`) fails when a file it writes matches an original asset, and `packaging/make-package.py` checks its stage the same way for the `.zip`, `.tar.gz`, `.dmg` and installer.
- **Ship the art pack in a package** ([ADR ROBO-380](../decisions/ROBO-380-package-can-hold-the-art-pack.md)): `-DRV2_INSTALL_ART_PACK=<rv2-art-N.tar.gz>` makes `cmake --install` put the pinned pack in `share/roboviolence/packs/robo_art` and the licence texts in `share/licenses/roboviolence2`. The packager adds the licences of the libraries it builds or bundles (`packaging/make-package.py` `stage_licences` lists them for our packages) to `licenses/` there. A missing file or another version stops the configure step. Off by default; no release package uses it.
- The game server loads its maps from `BV2_DATA_DIR` when set and from the package's `main/maps` (the game's own maps, `content/maps`, [ADR 0054](../decisions/0054-game-ships-its-own-maps.md)), and sends missing maps to clients.
- Launch scripts, language files, `roboviolence.defaults.cfg` and the game's own maps always come from the package's own `main/`.
- `--placeholders` (every test) plays on the base pack alone: generated placeholder textures and sounds, and the game's own maps (`content/maps`).
- Saved settings (`roboviolence.cfg`), `roboviolence.db`, logs and downloaded maps go to the per-user folder ([ADR 0007](../decisions/0007-data-root-pref-dir-config-layers.md), [ADR ROBO-281](../decisions/ROBO-281-user-folder-roboviolence.md)); `BV2_PREF_DIR` overrides it. The art pack goes to its `assets/` (Windows: `%LOCALAPPDATA%\RoboViolence\assets`). The first start copies an old `BaboViolent2/bv2` folder once and leaves it as it was:

  | OS | User folder |
  |---|---|
  | Windows | `%APPDATA%\RoboViolence` |
  | macOS | `~/Library/Application Support/RoboViolence` |
  | Linux | `${XDG_DATA_HOME:-~/.local/share}/RoboViolence` |

## Playing a local game

Run each program from its folder (a package folder, or `build/<preset>/runtime/`). Ports: game server TCP 3333 (and UDP 3333 for the server browser's ping), master TCP 10207.

| Program | Package | Arguments |
|---|---|---|
| Master server | `run-master` | none; only needed to test with a local master, with `BV2_MASTER_SERVERS` (below) |
| Game server | `run-server` | launch script name, default `CTF` (`main/LaunchScript/CTF.cfg`). The default applies only with no arguments: with `--config <file>`, also name the script |
| Client | `run-client` | one console command, e.g. `connect 127.0.0.1` |

- Server and client use the public master `master.roboviolence.com:10207` by default ([ADR 0028](../decisions/0028-built-in-public-master.md)), so a local server shows up there after 20 s. To test with a local master, start it first and set `BV2_MASTER_SERVERS=127.0.0.1:10207` for both the server and the client; `BV2_MASTER_SERVERS=none` keeps a server off every master.
- Players on other machines use the server's LAN IP instead of `127.0.0.1`.
- The server console reads commands from stdin (`maplistall`, `changemap <map>`, `quit`).
- Full test script: [Phase A manual test](https://github.com/Hub-Tansky/RoboViolence2/blob/58c91b2a660db2b290b0b5f504381980a6aedba2/docs/roadmap/phase-a-modern-portable-build/phase-a-manual-test.md).

## Tests

```bash
ctest --test-dir build/<preset> --output-on-failure
```

`ctest --test-dir build/<preset> -N` lists them.

## CI

Workflows are in `.github/workflows/`. Run them locally with `tools/review.sh` (`--full <preset>` adds build and ctest).

A PR that changes only docs-tier paths (the review gate's docs tier, REVIEW.md section 5, except `docs/build/linux.md` and `docs/protocol.md`, which `package-check` and ctest `protocol_doc` read) skips the build steps of `build`, `smoke`, `tidy` and `images`; the jobs still report success. Push to `main`, `release/*` and tags always runs everything ([ADR 0068](../decisions/0068-docs-only-prs-skip-the-build.md)). A new step in those jobs needs `if: env.DOCS_ONLY != 'true'` (ctest `docs_only` checks).

The repository's **main protection** ruleset requires these checks.

- `build`: Windows and Linux, on PRs, pushes to `main`, `release/*` and tags, and nightly on `main` (01:23 UTC). A tag's run also calls `macos`. Debug and `-release` presets; a build that fails only on link steps with a locked file is repeated once ([ADR ROBO-061](../decisions/ROBO-061-retry-a-build-stopped-by-a-locked-file.md)). Uploads the Release `roboviolence2-<preset>` packages and the Windows installer. The separate `release` job (not required) checks on every run that the release files are there and publishes them on a `v*` tag (ADR 0020).
- `smoke`: Linux ASan, ctest and a 10 s client run under xvfb.
- `scan`: `secret-scan.yml`.
- `architecture`.
- `hygiene`: paths, ignored files, size, encoding, content case, translations (`lang-check.py`) and hard-coded player text (`lang-literals.py`).
- `review`: `tools/review.sh` on PRs: scope, anti-gaming, protocol, review record.
- `format`: clang-format on the changed C/C++ lines of a PR or push (ADR 0045). Run locally with `tools/check-format.sh`, fix with the `git clang-format <merge-base>` command it prints.

Only the owner edits the required checks in **Settings → Rules → Rulesets → main protection**. Under **Require status checks to pass**, add the GitHub Actions job after it has run once on a PR. Branches may be behind `main`. To check the required job names, read the ruleset with the repository's [Git identity](../../AGENTS.md#agent-rules).

```sh
gh api repos/Hub-Tansky/RoboViolence2/rulesets/24412532 --jq '.rules[] | select(.type=="required_status_checks") | .parameters.required_status_checks[].context'
```

Not required:

- `codeql`, `clang-tidy`.
- `lint`: ruff, shellcheck and actionlint on the changed lines of a PR or push. Run locally with `pre-commit run lint-changed-lines --from-ref origin/main --to-ref HEAD`. Required since 2026-12-24 (ROBO-351).
- `package-check`: Linux package in a clean `ubuntu:24.04`.
- `macos`: macOS arm64 build, tests, packages and the package start check in one job, on pushes to `main` and `release/*` and nightly, not on PRs. Red with a cancelled job means GitHub had no runner ([ADR ROBO-388](../decisions/ROBO-388-macos-builds-in-their-own-workflow.md)).
- `package-smoke`: the Windows package: server, master, and client for 10 s, on Windows' software Direct3D 12 (WARP).
- `containers`: server images and the compose example; pushes `:<sha>` and `:latest` to GHCR from `main`, `:<sha>` only from `release/**` and `:<tag>` also from a `v*` tag ([ADR 0061](../decisions/0061-release-branch-for-production-hotfixes.md)).
- `ci-retry`: re-runs a `build` or `macos` run whose job never got a hosted runner. `macos`: about hourly, up to 8 attempts, while the commit is the branch head and has no green macOS run ([ADR ROBO-388](../decisions/ROBO-388-macos-builds-in-their-own-workflow.md)). `build`: at once, up to 3 attempts; a PR run only while it is the branch head ([ADR 0041](../decisions/0041-macos-ci-runner-not-acquired-retry.md)).
- `dependabot-automerge`: turns on auto-merge for Dependabot's GitHub Actions minor and patch PRs; majors and Docker stay manual, and a push by anyone else, a major or a Docker update turns auto-merge off ([ADR ROBO-250](../decisions/ROBO-250-dependabot-actions-auto-merge.md)).
- `backlog-move`: after a merge, moves the PR's backlog item in rv2-docs to Done, or Testing while a `(post-deploy)` criterion is unticked (`tools/backlog-move.py`; [ADR ROBO-249](../decisions/ROBO-249-backlog-item-moves-on-merge.md)).
- On `main`: `dependency-graph`. Nightly: `fuzz` (`fuzz.yml`, ASan fuzzer, 2 min per client message type; also by hand with `workflow_dispatch`) and `flake-watch` (`flake-watch.yml`, the `e2e_*` and `bots` tests 10 times each; a failure opens or comments on a "Flaky test: <name>" issue and pings ntfy; [ADR 0064](../decisions/0064-nightly-flake-watch.md)). Weekly: `osv-vcpkg` (OSV check of the vcpkg ports, `tools/osv-vcpkg.py`; reviewed findings go in `tools/osv-ignore.json`, [ADR ROBO-193](../decisions/ROBO-193-osv-ignore-list.md)). Weekly: `token-expiry` (days left on `SYMBOLS_TOKEN`; 14 or fewer, or a rejected token, pings ntfy and fails; [ADR ROBO-252](../decisions/ROBO-252-token-expiry-alert.md)). Weekly: `workflow-metrics` (one row of PR and `build` numbers for the past week appended to `30-dev/workflow-metrics.csv` in rv2-docs; [ADR ROBO-253](../decisions/ROBO-253-weekly-workflow-metrics.md)). Nightly, on a PR that changes the art pack pin and by hand: `art-pack` (`art-pack.yml`, downloads the art pack `game/src/ArtPack.cpp` pins, checks it with `tests/real_art_pack.py` and runs the art-pack client tests on it with `RV2_TEST_ART_PACK`; screenshots as an artifact, no goldens; a nightly failure pings ntfy; [ADR ROBO-315](../decisions/ROBO-315-ci-checks-the-pinned-art-pack.md)). By hand on a branch (`--ref <branch>`): `goldens` regenerates its screenshot goldens and shows before, after and diff images in the summary; commit its `goldens` artifact ([ADR ROBO-254](../decisions/ROBO-254-regenerate-goldens-in-ci.md)). Monthly: `vcpkg-baseline` opens a draft PR moving the vcpkg baseline, with port versions and the OSV result ([ADR ROBO-251](../decisions/ROBO-251-monthly-vcpkg-baseline-pr.md)); the owner closes and reopens it to start CI, agents may not ([ADR ROBO-251-2](../decisions/ROBO-251-2-bot-pr-ci-on-reopen.md)). Bump sooner when `osv-vcpkg` reports a port.

A newer commit cancels a PR's `build` run. Runs on `main`, `release/**` (ADR 0061) and tags always finish, and a failed `build` or `macos` on `main` or `release/**` sends the run URL and failed jobs to the owner's ntfy topic (`notify` job, `NTFY_TOPIC` secret).

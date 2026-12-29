# Architecture

Robo Violence 2: a free top-down multiplayer arena shooter (C++), built on the GPLv3 source release of BaboViolent 2. State: Phases A and B done; Phase C done, first release pending; Phase T steps 1–3 done. Backlog: `40-backlog/` in the private vault repo [rv2-docs](https://github.com/Hub-Tansky/rv2-docs) (ADR 0044); public bug intake: [issues](https://github.com/Hub-Tansky/RoboViolence2/issues).

## Summary

| Topic | Fact |
|---|---|
| Deliverables | `bv2` (client), `bv2dedicated` (headless server, `CONSOLE`) and `bv2master`. CI builds and tests all three on Windows, macOS and Linux (macOS in `macos.yml`, on main, `release/**`, tags and nightly only, ADR ROBO-388); the client runs 10 s under xvfb (ASan). Real games on each OS: not yet verified (Phase B step 2). |
| Build | CMake 3.25+, Ninja presets (`CMakePresets.json`), vcpkg manifest. Output in `build/<preset>/runtime/` ([ADR 0005](docs/decisions/0005-runtime-main-data-root.md)). |
| Platforms | Targets: Linux x64, macOS 12+ arm64, Windows 10 22H2 or later x64 ([ADR 0012](docs/decisions/0012-windows-10-22h2-minimum.md)); Windows API level pinned to Windows 10 20H1 (`NTDDI_VERSION`). `engine/zeven/include/platform.h` defines `BV2_PLATFORM_*`, `BV2_POSIX`; CMake force-includes it. |
| Modules | `game` (client, server, editor); `engine/babonet` networking (`bb_*`, `CThread` on `std::thread`); `engine/zeven` utilities (`zeven_core`: `dkc dksvar` + `CString/CVector/CMatrix`; `zeven_console`: no-op `dkt` for the server; `zeven_client`: `dkw dki dkgl dkt dkf dkp dks`); `engine/render` drawing (client only); `engine/dko` model loader; `engine/credentials` password HMAC proofs (libsodium); `masterserver`. |
| Dependencies | vcpkg (`vcpkg.json`, pinned baseline): sqlite3, libsodium (ADR 0014; the system library without vcpkg, ADR ROBO-379); feature `client`: sdl3, miniaudio, stb; feature `http`: curl (off, ADR 0002). Generated, committed: the compiled shaders (`engine/render/shaders/shaders.inc`). No libcurl or OpenSSL is linked by default. |
| Platform layer | SDL3 window and input (`dkw`, `dki`), miniaudio (`dks`) ([ADR 0006](docs/decisions/0006-sdl3-miniaudio-glad-platform-layer.md)). One client `main()` for all OSes. `dkw` keeps a key or mouse press until the next 30 Hz input read, so a tap shorter than one step still clicks (ROBO-303). |
| Tick | Fixed 30 Hz: every `update(float delay)` gets `1/30`; "frames" are a time unit (30 = 1 s). |
| Network | TCP, or WebSocket on `sv_webSocketPort` (off by default, ADRs ROBO-017, ROBO-426); raw structs `memcpy`'d from `game/src/netPacket.h`. Written down in [docs/protocol.md](docs/protocol.md). The server is authoritative for hits, damage, spawns, projectiles and flags; clients for their own movement. `playerID` (slot) differs from `babonetID` (connection). Protocol `GAME_VERSION_SV/CL` = 22100 (`game/src/Server.h:42`). Join and admin passwords are HMAC proofs over a per-connection challenge; master bans are HMAC-signed packets (`engine/credentials/include/Credentials.h`, ADR 0014, 0038). Server texts players see are `NET_SVCL_TEXT`: an `en.pot` key, arguments and an English fallback (`game/src/ServerText.h`, ADR ROBO-322). |
| Variants | `CONSOLE` = headless server (explicit file list in `game/CMakeLists.txt`). Direct3D, non-Pro and VLD code were removed in Step 1. |
| Config and secrets | Tracked: `config/roboviolence.defaults.cfg` with empty secrets, `content-seed/*.sql` for generated DBs. Real values stay local; gitleaks, hooks and CI enforce it ([config/README.md](config/README.md)). Player settings: user folder `RoboViolence/` with `roboviolence.cfg`, copied once from `BaboViolent2/bv2/` ([ADR ROBO-281](docs/decisions/ROBO-281-user-folder-roboviolence.md)). |
| Assets | The original assets are removed and blocked by hash (`tools/check-original-assets.py`). Only `content/languages/` (English source `en.pot`, guide), `content/LaunchScript/`, `content/bots/` (bot names), `content/maps/` (the owner's own maps, not BV2's), `content/textures/` (the free first-run splash), `content/videos/` (the menu background, ADR ROBO-466) and `content/fonts/` (Teko, OFL) remain, plus the weapon and projectile numbers in `content/weapons.tsv` and `content/projectiles.tsv`, compiled in (ADR ROBO-374); the build generates placeholders (`tools/gen-placeholder-content.py`) from the base pack manifest `content/base-pack.tsv` (id, file, author, licence per asset; ADR 0065), copied to `main/pack.tsv` and checked by `tools/check-pack.py` (with `--base`, an art pack is also checked against the base pack: power-of-two textures, alpha, types; ROBO-264). Game code loads by id through `bv2::assetPath` (`game/src/AssetRegistry.h`), from the manifest's ids compiled in at configure time (ADR 0066). Packs with their own `pack.tsv` (a build's `url` pack over the player's theme pack, `--pack` or `BV2_DATA_DIR`, over the art pack) stack over the base pack (ADRs 0069, ROBO-280); BV2 data is unsupported and nothing reads it (ADRs ROBO-278, ROBO-279). Map theme ids are aliases for four looks (`game/src/MapThemes.h`, ADR ROBO-259). Each look's floor and walls are assembled from map pieces picked per cell from its neighbours and a hash of them plus the cell position (`game/src/MapDecor.h`, ADRs ROBO-289, ROBO-292); a pack without the pieces draws the old three textures. The editor's decoration overrides replace a cell's pick (floor plate, floor decal, wall top, wall side, wall-top prop, wall spray), stored in the decoration section of `.bvm` version 20203; 20202 maps still load (`game/src/MapOverrides.h`, ROBO-298). Over the pieces, map lighting is faked without shaders: a light map baked per wall layout (ambient, sun shadow from wall heights, light shafts, light pools) laid over floor and walls with a modulate 2x blend, additive glow sprites (where the pack has the glow art) and particle emitters placed from the same seeds, off with `r_mapLighting` (`game/src/MapLight.h`, ADR ROBO-295). Wall tops carry flat props (pipe and cable runs along straight walls, loose props) placed from the same seeds, off with `r_mapProps` (`game/src/MapProps.h`, ADR ROBO-296); Scrap Deck's exhaust pipe gets an animated smoke loop where the pack has it (ROBO-311). Rare wall sprays (lines from `content/sprays/`, drawn in the pack's spray font over paint and wear masks, and marks) go on straight wall faces from the same seeds, off with `r_mapSprays` (`game/src/MapSprays.h`, ADR ROBO-297). The proprietary art pack downloads in the background into `assets/` in the user folder (ADR ROBO-281) and stacks over the base pack (`game/src/ArtDownloader.cpp`, ADR ROBO-260). A source build can fetch packs at configure time into `runtime/packs/` (`-DRV2_ASSETS`, `cmake/RV2Assets.cmake`, ADR ROBO-261); a package can hold the pinned art pack in `share/bv2/packs/robo_art` (`-DRV2_INSTALL_ART_PACK`, ADR ROBO-380). Tests run on a flat-colour fixture art pack; the nightly `art-pack` workflow checks the pinned pack itself (`tests/real_art_pack.py`, ADR ROBO-315). Ball skins: full-colour skins with a team mask from the art pack; without it a ball is one flat colour (`game/src/Skins.h`, ADRs ROBO-258, ROBO-285). |
| Interface | Menus, in-match menu and HUD draw on a grid 600 units high and as wide as the viewport's aspect; 800 wide layouts anchor left, centre or right (`game/src/UiGrid.h`, `CControl::anchor`, ADR ROBO-305). Controls and the menu shell draw through the noir kit (`game/src/UiKit.h`, ADR ROBO-263) with Teko and Barlow TTFs at natural width. The HUD draws outlined kit text with no frames (`game/src/ClientHud.cpp`, minimap in `Game::renderMiniMap`, ROBO-262); a Welcome page shows on the first 3 runs (`cl_welcomeRuns`). |
| Encoding | UTF-8 without BOM, LF; `tools/check-encoding.py`. Some comments hold U+FFFD where upstream lost accents. |
| Supply chain | Dependency graph fed by vcpkg (`dependency-graph.yml`, on push to `main`); Dependabot alerts and security updates on; Dependabot version updates for GitHub Actions (`.github/dependabot.yml`), minor and patch merged automatically when green (`dependabot-automerge.yml`); CodeQL `c-cpp` and `actions` (`codeql.yml`, not required). Dependabot and OSV can't read vcpkg purls; `osv-vcpkg.yml` (weekly) queries OSV by each port's upstream commit (`tools/osv-vcpkg.py`); reviewed findings that reach no shipped binary are in `tools/osv-ignore.json` with a review date ([ADR ROBO-193](docs/decisions/ROBO-193-osv-ignore-list.md)). `vcpkg-baseline.yml` opens a draft PR bumping the vcpkg baseline monthly (`tools/vcpkg-ports-diff.py`); bump sooner when OSV reports a port. |
| Website | roboviolence.com is built and deployed from [Hub-Tansky/rv2-website](https://github.com/Hub-Tansky/rv2-website) ([ADR 0036](docs/decisions/0036-website-in-rv2-website-repository.md)); its tests read the release file names from `build.yml`. |
| Hosting | Server images from `packaging/docker/Dockerfile` (GHCR on `main`; `:<sha>` only on `release/**`, `:<tag>` also on a `v*` tag, ADR 0061), runbook [docs/ops/runbook.md](docs/ops/runbook.md). |
| Known defects | Backlog items with `kind: bug`: `40-backlog/` in [Hub-Tansky/rv2-docs](https://github.com/Hub-Tansky/rv2-docs) ([ADR 0044](docs/decisions/0044-backlog-in-the-rv2-docs-vault.md)). |
| Decisions | [docs/decisions/README.md](docs/decisions/README.md) is the ADR index. |

### Open items

- **Master server:** `MasterClient` is reconstructed (the original class is missing from the source release); its timeout is an assumption. See [masterserver/README.md](masterserver/README.md).
- **Graphics:** `engine/render` draws with SDL_GPU: Metal, Direct3D 12 or Vulkan, picked by SDL at run time (ADR ROBO-441). The game sets state through its `gl*` functions, which are ours, not OpenGL. The server needs no graphics library.
- **Sounds are OGG** (`stb_vorbis.c`, required; Linux `libstb-dev` lacks it, see the [Linux build](docs/build/linux.md#without-vcpkg-cloud-sessions)). The placeholders have no music. PNG textures and TTF fonts need `stb_image.h` and `stb_truetype.h` (required).
- **Frame pacing:** the main loop never waits on its own; vsync (`cl_enableVSync`, default on) paces a visible focused window, `main.cpp` sleeps when the window is unfocused or hidden.
- **HiDPI:** `dkwGetResolution()` is the pixel size; the UI math assumes nothing else. Untested on a Retina display.
- **Warnings:** every target builds with `-Werror` / `/WX`. Cosmetic classes (unused names, signed compares, initialiser order) are off for `game` and `masterserver` (`bv2_target_legacy_strict`); about 4800 string-literal-to-`char*` warnings are suppressed.
- **clang-tidy** runs in CI as a non-required job.

## Modules

One row per module directory. `tools/check-architecture.sh` fails when a directory under `engine/`, `packaging/` or `content/`, or `game/src`, `masterserver/src`, `tests` or `tools` holds tracked files and has no row, or when a row names a directory without tracked files. Files get no rows: a file's purpose is in its header comment, its module README or the ADR that added it. The per-file table this replaced (ADR 0063) is in `git show 276d92d:ARCHITECTURE.md`.

| directory | purpose |
|---|---|
| `engine/babonet/` | Networking library: `bb_*` API, `CThread` on `std::thread`; see [README](engine/babonet/README.md) |
| `engine/credentials/` | Password HMAC proofs and signed master ban packets (libsodium, ADR 0014, 0038); see [README](engine/credentials/README.md) |
| `engine/dko/` | `.DKO` model loader; see [README](engine/dko/README.md) |
| `engine/render/` | Drawing: takes geometry and draws it with SDL_GPU (ADR ROBO-441); see [README](engine/render/README.md) |
| `engine/zeven/` | Engine utilities: `zeven_core` (`dkc dksvar`, `CString/CVector/CMatrix`), `zeven_console` (no-op `dkt` for the server), `zeven_client` (`dkw dki dkgl dkt dkf dkp dks`); see [README](engine/zeven/README.md) |
| `game/` | Targets `bv2`, `bv2dedicated`, `bv2server_lib`; [README](game/README.md), glossary [CONTEXT.md](game/CONTEXT.md) |
| `game/src/` | Client, server and editor sources; `netPacket.h` is the wire format, `CONSOLE` builds the headless server |
| `masterserver/` | Target `bv2master`; see [README](masterserver/README.md) |
| `masterserver/src/` | Master server sources |
| `tests/` | ctest suite (`tests/CMakeLists.txt`, `ctest -N` lists the tests): unit tests, `harness/` in-process server, `corpus/` packet samples, `autotest/` client scripts, `golden/` screenshot goldens, `e2e/` scenarios |
| `tools/` | Repo checks (`check-*`, guard files), `review.sh`, `merge-risk.py`, `lint-changed.py` (Python, shell and workflows, ADR ROBO-351), `babonet-ping.py` (UDP ping probe), generators (placeholders, icons), `lang-check.py`, `lang-literals.py` (hard-coded text, ADR ROBO-021), `lang-kit.py` (translation kit screens and limits, ADR ROBO-318), `lang-pseudo.py` (pseudo-locale, ADR ROBO-319), `lang-translate.py` (machine translation with Claude, ADR ROBO-321, ROBO-339), the glTF to `.DKO` converter (ADR 0070), packaging and release helpers |
| `tools/playtest/` | Playtest pull agent for the owner's Mac (ADR 0017); see [README](tools/playtest/README.md) |
| `tools/staging/` | Staging pull deploy and health watch (ADR 0018); see [README](tools/staging/README.md) |
| `packaging/docker/` | Server and master images (`Dockerfile`), master entrypoint, Caddy for the admin APIs; runbook [docs/ops/runbook.md](docs/ops/runbook.md) |
| `packaging/icons/` | Application icons per OS, generated by `tools/gen-app-icon.py` |
| `packaging/legal/` | Art licence and trademark policy copied from rv2-art, shipped in every package beside `LICENSE.txt` and `NOTICE.txt` (ADR ROBO-266) |
| `packaging/l10n/` | Installer and store texts: `installer.pot`, `store.pot`, `<ll>/*.po` (ADR ROBO-320) |
| `packaging/linux/` | Linux desktop entry and store metadata (AppStream MetaInfo, ADR ROBO-381) |
| `packaging/macos/` | macOS bundle `Info.plist` template and `.dmg` layout (ADR 0030) |
| `packaging/scripts/` | Start scripts shipped in the packages |
| `packaging/windows/` | Inno Setup installer, Windows manifest and resource template |
| `content/LaunchScript/` | Dedicated-server launch scripts per mode (ADR 0053) |
| `content/bots/` | Bot names (`main/bots/names.txt` at runtime) |
| `content/fonts/` | The base pack's font, Teko Medium, with its OFL licence (ADR ROBO-391); the build copies both into `main/fonts` |
| `content/languages/` | English source `en.pot` (translators' template, every visible string, ADR ROBO-021) and translations; Options > Video & audio picks one at run time; see [README](content/languages/README.md) |
| `content/maps/` | The owner's maps (not BV2's) |
| `content/sprays/` | Wall spray lines (`main/sprays/lines.txt`, ADR ROBO-297) |
| `content/textures/` | The base pack's real images, GPL (the first-run splash, ADR ROBO-275); the build copies them into `main/textures` |
| `content/videos/` | The main menu's looping background by The Tella Team, CC0 (ADR ROBO-466); the build copies it into `main/videos` |
| `config/` | Example configs with empty secrets; see [README](config/README.md) |
| `content-seed/` | SQL schemas and defaults for generated databases |
| `docs/` | Build guides (`build/`), ADRs (`decisions/`), runbook (`ops/`), agent skill config (`agents/`) |
| `.github/` | CI workflows, the vcpkg and docs-only setup actions, Dependabot, issue and PR templates |
| `.githooks/` | Commit and push hooks (ADR 0045) |
| `.claude/` | Agent skills shipped with the repo (`rv2-code-review`), Claude Code settings and the guard hook (`hooks/guard.py`) |

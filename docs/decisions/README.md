# Architecture decision records

One file per non-obvious decision, named after the scope item that makes it: `ROBO-NNN-kebab-title.md` (a second decision of the same item: `ROBO-NNN-2-kebab-title.md`). Parallel PRs took the same next number four times; a scope item's number is already unique ([ADR ROBO-248](ROBO-248-adrs-named-by-scope-item.md)). The files `0001` to `0070` keep their numbers; never add a new `NNNN-` file.

## Rules

- An ADR's id is its number (`0042`) or its scope item (`ROBO-248`, `ROBO-248-2`). Cite it as `ADR <id>`.
- An accepted ADR is never edited except for its **Status** line. To change a decision, write a new ADR and mark the old one `Superseded by <id>`.
- Keep it under one screen. Cite code as `path:line`; link the scope item (ROBO-NNN), issue, PR or file it affects.
- Add every new ADR to the index below, as a new last row.
- An ADR moved to another repository keeps its id here: its index row links the file there with status `Moved to <repo> (<id>)`, <id> being the ADR that moved it.

## Format

```markdown
# ROBO-NNN: <decision as an imperative phrase>   (a second ADR of the item: # ROBO-NNN-2: ...)

- Status: Accepted | Superseded by <id> | Deprecated
- Date: YYYY-MM-DD
- Affects: <scope item, issue, PR or file>

## Context
Facts that force the decision, with `path:line` citations. 2–5 bullets.

## Decision
What we do, in one or two sentences.

## Consequences
- What gets easier or harder; follow-up work it creates.
- Rejected options, one line each, with the reason.
```

## Index

| ADR | Decision | Status |
|---|---|---|
| [0001](0001-ninja-generator-on-all-presets.md) | Use the Ninja generator on all presets, MSVC included | Accepted |
| [0002](0002-compile-out-libcurl.md) | Compile out libcurl in Phase A | Accepted |
| [0003](0003-keep-opengl-2.1-then-sdl-gpu.md) | Keep OpenGL 2.1 for Phase A; isolate the renderer, then move it to SDL_GPU | Done (ROBO-441) |
| [0004](0004-project-name-roboviolence2.md) | Name the project RoboViolence 2, an unofficial fork of BaboViolent 2 | Superseded by 0008 |
| [0005](0005-runtime-main-data-root.md) | Keep the `main/` data root; the runtime dir assembles it | Accepted (amended by 0016; amended by ROBO-474) |
| [0006](0006-sdl3-miniaudio-glad-platform-layer.md) | SDL3, miniaudio and glad behind the unchanged dk* APIs | Accepted (amended by ROBO-392, ROBO-435, ROBO-441) |
| [0007](0007-data-root-pref-dir-config-layers.md) | Data root, per-user pref dir and layered config | Accepted (amended by 0016, 0028, ROBO-281; layer 1 renamed by ROBO-060; `share/` folder by ROBO-474) |
| [0008](0008-display-name-robo-violence-2.md) | Spell the display name "Robo Violence 2" | Accepted (identifier timing amended by 0009; Linux app ID by ROBO-378; in-game name by 0017; fork wording dropped by ROBO-346) |
| [0009](0009-rename-internal-identifiers-continuously.md) | Rename internal identifiers continuously; interface names wait for §H | Accepted (refactor items only since 0058; prefix and timing amended by ROBO-278) |
| [0010](0010-bv2-asset-compat-and-gui-freeze.md) | Keep BV2 asset compatibility and the BV2 interface until replacement assets ship | Superseded for assets by ROBO-278; GUI freeze kept (amended by 0019, 0038, 0046) |
| [0011](0011-gettext-po-translations.md) | Use gettext PO for translations, keep .lang loading, default to the OS language | Accepted (amended by ROBO-317) |
| [0012](0012-windows-10-22h2-minimum.md) | Support Windows 10 22H2 and later as the minimum Windows target | Accepted |
| [0013](0013-r3-restore-normal-and-pro-rulesets.md) | Restore the Normal and Pro rulesets (fix R3) | Accepted (amended by 0052) |
| [0014](0014-libsodium-hmac-for-credentials.md) | Use libsodium for the credential HMAC and nonces | Accepted (amended by 0038, ROBO-379) |
| [0015](0015-admin-http-api-behind-tls-proxy.md) | Remote admin is an HTTP API behind a TLS reverse proxy | Accepted |
| [0016](0016-player-data-lookup-and-package-content.md) | The client finds the player's BV2 data; the package supplies its own content | Accepted (amended by 0033, 0040, 0042, 0054, ROBO-279) |
| [0017](0017-playtest-pull-agent.md) | Test main builds on the owner's Mac with a pull agent | Accepted (amended by ROBO-354) |
| [0018](0018-staging-pull-deploy.md) | Staging deploys itself by pull, pinned to a commit, only when empty | Accepted |
| [0019](0019-in-game-name-and-fork-credits.md) | The game shows its own name and credits the original as an unofficial fork | Accepted (fork wording dropped by ROBO-346) |
| [0020](0020-package-and-release-format.md) | Package and release format; engine-only public releases | Accepted (amended by ROBO-441, ROBO-474, ROBO-475) |
| [0021](0021-cstring-one-argument-is-text.md) | A one-argument CString is text; formatting needs arguments | Accepted |
| [0022](0022-advertised-server-address.md) | The master lists an advertised address only from private sources | Accepted |
| [0023](0023-step-review-subagent-in-repo.md) | The step-closing review subagent and its rubric live in the repo | Superseded by 0037 |
| [0024](0024-github-project-is-the-backlog.md) | The private GitHub Project is the backlog; no roadmap files in the repo | Superseded by 0044 |
| [0025](0025-client-autotest-mode.md) | Test the real client through a scripted autotest mode | Accepted (amended by ROBO-474) |
| [0026](0026-screenshot-goldens.md) | Screenshot goldens are Linux llvmpipe frames compared within a tolerance | Accepted (amended by 0043, ROBO-398) |
| [0027](0027-several-game-servers-per-host.md) | Several game servers on one host share one image, one env file and one admin proxy | Accepted |
| [0028](0028-built-in-public-master.md) | The client and server ship with the public master built in | Accepted |
| [0029](https://github.com/Hub-Tansky/rv2-website/blob/main/docs/decisions/0029-static-website-on-github-pages.md) | The website is static HTML on GitHub Pages; downloads come from the GitHub releases API | Moved to rv2-website (0036) |
| [0030](0030-app-icon-and-dmg-layout.md) | One committed application icon for every OS; the .dmg shows only the app and Applications | Accepted (Linux icon names by ROBO-378; client binary by ROBO-474) |
| [0031](0031-linux-deb-package.md) | A .deb with the client and bv2dedicated beside the Linux .tar.gz | Accepted (amended by ROBO-441, ROBO-474, ROBO-475) |
| [0032](0032-discord-release-post.md) | The release job posts each release to Discord through a webhook | Accepted |
| [0033](0033-first-run-dialog-recommends-bv2-zip.md) | The first-run data dialog recommends the original BV2 zip and can open it | Superseded by 0040 (removed by ROBO-279) |
| [0034](0034-player-data-retention-and-privacy-policy.md) | Player IPs stay on the server, personal data on disk expires, and a privacy policy says so | Accepted (installer link and option dropped by ROBO-155; `CACHE_LIST_REMOTE` removed by ROBO-495) |
| [0035](https://github.com/Hub-Tansky/rv2-website/blob/main/docs/decisions/0035-website-tailwind-install-page-agent-files.md) | The website uses Tailwind from its CDN, has a separate install guide and publishes files for AI agents | Moved to rv2-website (0036) |
| [0036](0036-website-in-rv2-website-repository.md) | The website lives in Hub-Tansky/rv2-website | Accepted |
| [0037](0037-review-rubric-single-repo-copy.md) | The review rubric has one repo copy, and the gate checks its hash | Superseded by 0047 |
| [0038](0038-dead-accounts-hidden-admin-and-ban-secrets-hardened.md) | Dead account pages are hidden; admin and master ban secrets meet NIST SP 800-63B-4 | Accepted (`cachebanremote` removed by ROBO-495) |
| [0039](0039-widescreen-stretch-shows-more-map.md) | Widescreen (Stretch) shows more map sideways instead of stretching a 4:3 view | Accepted (amended by ROBO-366, ROBO-337) |
| [0040](0040-first-run-downloads-original-data.md) | The first-run box downloads the original BV2 data with the OS's own curl and unzip tools | Superseded by ROBO-279 |
| [0041](0041-macos-ci-runner-not-acquired-retry.md) | Build branches through their PR only, and re-run a build whose job never got a runner | Accepted (amended by 0056, ROBO-388) |
| [0042](0042-game-assets-option-remembers-placeholders.md) | Options "Game assets" sets the BV2 data folder, and "Use placeholders" is remembered | Superseded by ROBO-279 |
| [0043](0043-first-start-fullscreen-desktop-and-game-browser.md) | A new player starts fullscreen at the desktop resolution, on the Game Browser tab | Accepted (amended by 0055) |
| [0044](0044-backlog-in-the-rv2-docs-vault.md) | The backlog is one Markdown file per scope item in the private rv2-docs vault | Superseded by ROBO-480 |
| [0045](0045-cpp-lint-pre-commit-on-changed-lines.md) | clang-format and clang-tidy run on commit through pre-commit, on changed lines only; clang-format also in CI | Accepted |
| [0046](0046-main-menu-shows-release-version-from-tag.md) | The main menu shows the release version from the tag, not the protocol number | Accepted |
| [0047](0047-two-axis-review-replaces-thermo-nuclear.md) | PR review runs isolated Standards and Spec workers from a vendored skill | Accepted (amended by 0057, 0059, ROBO-350, ROBO-480) |
| [0048](0048-client-crash-report-in-pref-dir.md) | Write client crash reports as a text file in the pref dir | Accepted |
| [0049](0049-server-side-bots-for-empty-servers.md) | Server-side bots fill empty servers to a target population | Accepted (amended by ROBO-338) |
| [0050](0050-client-frame-pacing-and-sleep.md) | Client frame pacing follows vsync and window state; the display sleeps outside play | Accepted |
| [0051](0051-release-symbols-kept-privately-per-tag.md) | Keep release debug symbols privately, per tag in the rv2-docs vault | Accepted (names by ROBO-474, ROBO-475) |
| [0052](0052-public-servers-play-pro-ruleset.md) | The shipped launch scripts play the Pro ruleset | Accepted |
| [0053](0053-three-public-servers-and-owner-defaults.md) | Three public servers, the owner's defaults, disabled secondaries hidden | Accepted (amended by 0054, ROBO-343) |
| [0054](0054-game-ships-its-own-maps.md) | The game ships its own maps in content/maps | Accepted (amended by ROBO-330, ROBO-358) |
| [0055](0055-browser-refresh-uses-a-fresh-master-session.md) | The server browser's Refresh uses a fresh master session | Accepted |
| [0056](0056-main-ci-runs-finish-notify-nightly-fuzz.md) | Main CI runs finish, a red main notifies the owner, fuzz runs nightly | Accepted (amended by ROBO-388) |
| [0057](0057-review-record-keyed-to-patch-id-post-deploy-criteria.md) | The review record is keyed to the diff's patch-id; post-deploy criteria don't block | Accepted |
| [0058](0058-agent-rule-order-ground-rules-3-4-refactor-only.md) | Agent rules have an order; ground rules 3 and 4 apply only in refactor items | Accepted (rule 3 amended by ROBO-278) |
| [0059](0059-slim-review-docs-gate-only-incremental-rounds.md) | Docs PRs get no review worker; later rounds review only the new commits | Accepted (amended by ROBO-350) |
| [0060](0060-merge-by-risk-tier-with-owner-brief.md) | Merge by risk tier; MEDIUM and HIGH PRs carry an owner brief | Accepted (amended by ROBO-250, ROBO-348, ROBO-349) |
| [0061](0061-release-branch-for-production-hotfixes.md) | Refactor on main; production hotfixes on a release branch | Accepted |
| [0062](0062-asset-packs-mode-modules-client-independent-server.md) | Asset packs, mode modules and a client-independent server are the long-term direction | Accepted (R6 superseded by ROBO-278) |
| [0063](0063-architecture-lists-modules-not-files.md) | ARCHITECTURE.md lists module directories, not files | Accepted |
| [0064](0064-nightly-flake-watch.md) | A nightly workflow repeats the e2e and bots tests and files one issue per flaky test | Accepted |
| [0065](0065-asset-pack-manifest.md) | An asset pack is a folder with a pack.tsv manifest; the base pack's is content/base-pack.tsv | Accepted (amended by ROBO-264, ROBO-391, ROBO-392, ROBO-466) |
| [0066](0066-game-loads-assets-by-id.md) | Game code loads assets by id; the base manifest's ids are compiled in | Accepted |
| [0067](0067-font-bytes-and-ttf-baking.md) | Text is one byte per glyph; bytes 160-255 hold 96 extra letters; a TTF is baked to babo.tga widths | Accepted (amended by ROBO-391) |
| [0068](0068-docs-only-prs-skip-the-build.md) | A docs-only PR skips the build steps; its required checks still report success | Accepted |
| [0069](0069-asset-packs-stack-over-the-base-pack.md) | Asset packs stack over the base pack; the BV2 data is an optional pack on top | Accepted (amended by ROBO-264, ROBO-260, ROBO-278, ROBO-279, ROBO-280) |
| [0070](0070-gltf-converts-to-dko.md) | New models are authored as glTF and converted to .DKO offline | Accepted (amended by ROBO-247) |
| [ROBO-150](ROBO-150-report-players-by-email.md) | Players report by email from the match menu; the game sends nothing | Accepted |
| [ROBO-248](ROBO-248-adrs-named-by-scope-item.md) | Name new ADRs after their scope item, not the next number | Accepted |
| [ROBO-249](ROBO-249-backlog-item-moves-on-merge.md) | A merged PR's backlog item moves to Done or Testing by workflow | Superseded by ROBO-480 |
| [ROBO-250](ROBO-250-dependabot-actions-auto-merge.md) | Dependabot's GitHub Actions minor and patch updates merge themselves when green | Accepted |
| [ROBO-251](ROBO-251-monthly-vcpkg-baseline-pr.md) | A monthly workflow opens a draft PR that bumps the vcpkg baseline | Accepted (amended by ROBO-251-2) |
| [ROBO-252](ROBO-252-token-expiry-alert.md) | A weekly check pings the owner 14 days before SYMBOLS_TOKEN expires | Accepted |
| [ROBO-251-2](ROBO-251-2-bot-pr-ci-on-reopen.md) | The owner starts CI on the bot's vcpkg PR by closing and reopening it | Accepted |
| [ROBO-253](ROBO-253-weekly-workflow-metrics.md) | A weekly workflow appends PR and CI numbers to a CSV in rv2-docs | Accepted |
| [ROBO-254](ROBO-254-regenerate-goldens-in-ci.md) | A workflow run by hand on a branch regenerates its screenshot goldens and shows before and after | Accepted |
| [ROBO-256](ROBO-256-claude-code-guard-hooks.md) | A Claude Code hook refuses forbidden commands and a commit hook refuses Claude trailers | Accepted (amended by ROBO-257, ROBO-446) |
| [ROBO-258](ROBO-258-full-colour-skins-with-team-mask.md) | Full-colour ball skins from the art pack take team colour on a mask; BV2 skins stay the fallback | Superseded by ROBO-465 |
| [ROBO-259](ROBO-259-four-map-looks-alias-theme-ids.md) | Four map looks; the 23 theme ids map files store are aliases, unknown ids get Wasteland | Accepted (amended by ROBO-285) |
| [ROBO-260](ROBO-260-art-pack-downloads-beside-the-gpl-game.md) | The proprietary art pack downloads in the background into robo_art/ and stacks over the base pack, with no restart | Accepted (folder amended by ROBO-281; amended by ROBO-280, ROBO-380) |
| [ROBO-261](ROBO-261-build-option-fetches-game-assets.md) | `-DRV2_ASSETS` fetches the art pack, the original data or a pack URL at configure time into runtime/packs/, never packaged | Accepted (amended by ROBO-278, ROBO-279, ROBO-280, ROBO-380) |
| [ROBO-264](ROBO-264-art-pack-checks-and-fixture.md) | An art pack is checked against the base pack, and CI plays a generated fixture art pack | Accepted (amended by ROBO-315, ROBO-330, ROBO-391, ROBO-465) |
| [ROBO-268](ROBO-268-macos-builds-on-main-and-nightly.md) | macOS builds run on main, release branches, tags and nightly, not on PRs | Accepted (amended by ROBO-388) |
| [ROBO-247](ROBO-247-animated-gltf-samples-into-dko-frames.md) | An animated glTF is sampled into DKO frames at 10 per second; morph targets and skins are baked per frame | Accepted |
| [ROBO-265](ROBO-265-ttf-missing-letter-draws-plain-letter.md) | A TTF font without a letter draws its plain letter; Teko may make text up to 20 % wider | Accepted |
| [ROBO-274](ROBO-274-art-pack-hits-oil-and-coolant.md) | Art pack hits spray oil and coolant; BV2 blood stays red | Superseded by ROBO-288 |
| [ROBO-266](ROBO-266-packages-ship-the-art-licence-texts.md) | Packages ship the art licence texts and a NOTICE; the art stays downloaded | Accepted (amended by ROBO-380) |
| [ROBO-275](ROBO-275-free-splash-in-content-textures.md) | The free first-run splash is a real image in content/textures, drawn at 16:9 covering the window | Accepted (amended by ROBO-391) |
| [ROBO-278](ROBO-278-drop-bv2-asset-compatibility.md) | Drop BV2 data compatibility; name things RoboViolence outside and robo inside; rename only with big rewrites | Accepted (amended by ROBO-391, ROBO-392, ROBO-474, ROBO-475) |
| [ROBO-281](ROBO-281-user-folder-roboviolence.md) | The user folder is RoboViolence, copied once from BaboViolent2/bv2 | Accepted |
| [ROBO-279](ROBO-279-remove-bv2-data-paths.md) | The game reads no BV2 data; a data root must be a pack with main/pack.tsv | Accepted (amended by ROBO-280, ROBO-285) |
| [ROBO-288](ROBO-288-red-hit-spray-again.md) | Hit spray and floor splats are red again; the art pack's splats are smaller | Accepted |
| [ROBO-289](ROBO-289-automatic-map-decoration-and-faked-lighting.md) | Map decoration is automatic with optional overrides; map lighting is faked without shaders | Accepted (amended by ROBO-292) |
| [ROBO-292](ROBO-292-map-pieces-seeded-by-local-content.md) | Map pieces are seeded by the cells around them, not the whole map | Accepted |
| [ROBO-295](ROBO-295-baked-light-map-over-map-pieces.md) | Map lighting is a baked light map with a modulate 2x blend, only over the map pieces | Accepted (amended by ROBO-469) |
| [ROBO-296](ROBO-296-wall-top-props-from-the-map-seeds.md) | Wall-top props are flat sprites placed from the map seeds, runs along straight walls | Accepted (amended by ROBO-476) |
| [ROBO-297](ROBO-297-wall-sprays-runtime-text-from-the-map-seeds.md) | Wall sprays are runtime text over paint masks, placed from the map seeds | Accepted |
| [ROBO-305](ROBO-305-ui-grid-follows-the-aspect.md) | The interface grid is 600 units high and as wide as the screen's aspect | Accepted (amended by ROBO-366) |
| [ROBO-262](ROBO-262-hud-outlined-text.md) | The HUD is outlined kit text without frames | Accepted |
| [ROBO-263](ROBO-263-noir-ui-kit.md) | One drawing kit styles every menu control; legacy pages keep their layout | Accepted (amended by ROBO-391 and ROBO-466) |
| [ROBO-315](ROBO-315-ci-checks-the-pinned-art-pack.md) | CI checks the pinned art pack, without goldens | Accepted |
| [ROBO-317](ROBO-317-en-pot-source-plurals-placeholders-tags.md) | en.pot is the English source; plurals, named placeholders and colour tags | Accepted |
| [ROBO-318](ROBO-318-translation-kit.md) | Translation kit: context comments, box limits from a client text trace, screens, glossary, style prompt | Accepted |
| [ROBO-319](ROBO-319-pseudo-locale-and-label-fit.md) | Pseudo-locale, label fit rule (80 % then ellipsis) and per-box text-fit test | Accepted (accepted overruns: ROBO-356) |
| [ROBO-320](ROBO-320-installer-and-store-texts.md) | Installer and store texts as PO catalogs (`packaging/l10n`), Inno languages and `.desktop` comments from them | Accepted (vendored Romanian wizard: ROBO-356) |
| [ROBO-321](ROBO-321-machine-translation-first.md) | Machine translation first: `tools/lang-translate.py` with Claude, checks, back-translation, fuzzy until checked, spot check before shipping | Accepted (amended by ROBO-339, ROBO-356) |
| [ROBO-337](ROBO-337-editor-without-bomb-sites.md) | The editor has no bomb sites; the decoration tool picks the wall under the mouse | Accepted |
| [ROBO-339](ROBO-339-translate-through-claude-code.md) | `lang-translate.py --via claude-code`: the same requests through `claude -p` on a Claude subscription, no API key | Accepted |
| [ROBO-322](ROBO-322-server-texts-as-keys.md) | Server texts players see travel as language keys with an English fallback (`NET_SVCL_TEXT`) | Accepted |
| [ROBO-330](ROBO-330-no-generated-maps.md) | The game ships and tests only its own maps | Accepted |
| [ROBO-021](ROBO-021-language-picker-and-hard-coded-text-check.md) | Language picker, every visible string in en.pot, hard-coded text check | Accepted |
| [ROBO-346](ROBO-346-credit-babo-without-fork-wording.md) | Credit BaboViolent 2 as "built on the GPLv3 source release", never as a fork | Accepted |
| [ROBO-348](ROBO-348-drop-copilot-review-from-high-tier.md) | HIGH PRs no longer wait for a Copilot review | Accepted |
| [ROBO-354](ROBO-354-playtest-agent-takes-nightly-builds.md) | The playtest agent also takes green nightly builds | Accepted (amended by ROBO-388) |
| [ROBO-356](ROBO-356-owner-accepted-translations.md) | Owner acceptance (`X-Owner-Acceptance`) in place of a spot check, listed accepted box overruns, vendored Romanian Inno wizard | Accepted |
| [ROBO-358](ROBO-358-shipped-maps-use-format-20203.md) | Ship the game's maps in format 20203, deploy them to production only after a release that reads it | Accepted |
| [ROBO-359](ROBO-359-direct-fire-starts-at-the-ball.md) | Direct fire starts at the ball, not at the weapon model's muzzle | Accepted |
| [ROBO-360](ROBO-360-player-positions-every-tick.md) | The server sends player positions every tick | Accepted |
| [ROBO-366](ROBO-366-remove-widescreen-bars.md) | Remove the "Widescreen (Bars)" 4:3 mode; the view always fills the window | Accepted |
| [ROBO-349](ROBO-349-high-prs-are-playtested-on-the-mac.md) | A HIGH PR that changes the game is playtested as a Mac build of its branch, not on staging | Accepted |
| [ROBO-350](ROBO-350-high-prs-need-a-risk-report.md) | The review gate requires a Risk report on every HIGH PR | Accepted |
| [ROBO-351](ROBO-351-lint-python-shell-workflows-on-changed-lines.md) | ruff, shellcheck and actionlint run on commit and in CI, on changed lines only | Accepted |
| [ROBO-378](ROBO-378-linux-app-id-com-roboviolence.md) | Use `com.roboviolence.RoboViolence2` as the Linux app ID | Accepted (amended by ROBO-474) |
| [ROBO-374](ROBO-374-weapon-numbers-in-tables-compiled-in.md) | Weapon, projectile and pickup numbers live in two tables, compiled in | Accepted |
| [ROBO-379](ROBO-379-system-libsodium-without-vcpkg.md) | Use the system libsodium when vcpkg's package is missing | Accepted |
| [ROBO-285](ROBO-285-remove-bv2-shaped-assets.md) | The base pack lists only assets the game can show; BV2 skins and old theme folders are gone | Accepted (amended by ROBO-465) |
| [ROBO-391](ROBO-391-png-and-teko-in-the-base-pack.md) | The base pack uses PNG textures and the Teko font; the TGA and bitmap font loaders are gone | Accepted |
| [ROBO-392](ROBO-392-ogg-sounds-only.md) | Sounds are OGG in both packs; the WAV loader is gone and `stb_vorbis.c` is required | Accepted |
| [ROBO-380](ROBO-380-package-can-hold-the-art-pack.md) | A package can hold the art pack through an install option | Accepted (amended by ROBO-474) |
| [ROBO-193](ROBO-193-osv-ignore-list.md) | osv-vcpkg skips reviewed findings until a review date | Accepted |
| [ROBO-381](ROBO-381-linux-metainfo-file.md) | One committed MetaInfo file for every Linux package, its texts from `store.pot` | Accepted |
| [ROBO-388](ROBO-388-macos-builds-in-their-own-workflow.md) | macOS builds run in their own workflow, in one job, retried about hourly | Accepted |
| [ROBO-338](ROBO-338-bots-are-never-pushed-to-a-stop.md) | Other players bend a bot's way, never stop it; a map change doesn't reseed `rand()` | Accepted (amended by ROBO-012) |
| [ROBO-061](ROBO-061-retry-a-build-stopped-by-a-locked-file.md) | CI repeats a build once when only link steps on locked files failed | Accepted (amended by ROBO-430) |
| [ROBO-203](ROBO-203-repeated-handshake-only-after-a-map-download.md) | The server answers a repeated join handshake only after a map download | Accepted |
| [ROBO-398](ROBO-398-screenshots-in-the-pictures-folder.md) | P and L screenshots are PNGs in the pictures folder, with the user folder as fallback | Accepted |
| [ROBO-413](ROBO-413-narrower-hits-and-side-barrels.md) | Narrower hits per gun and dual machine gun side barrels keep the original balance | Accepted |
| [ROBO-069](ROBO-069-windows-ci-draws-on-mesa-llvmpipe.md) | Windows CI draws on a pinned Mesa llvmpipe build | Superseded by ROBO-441 (amended by ROBO-474) |
| [ROBO-012](ROBO-012-headless-rules-player-commands-seeded-random.md) | Movement in the rules, player commands and one random generator per game | Accepted |
| [ROBO-017](ROBO-017-transport-seam-and-websocket.md) | The server's byte stream has a transport seam, with WebSocket beside TCP | Accepted (amended by ROBO-426) |
| [ROBO-280](ROBO-280-theme-pack-over-the-art-pack.md) | A player's theme pack stacks over the art pack; a pack that breaks the manifest rules is refused | Accepted (amended by ROBO-465) |
| [ROBO-137](ROBO-137-server-corrects-illegal-moves.md) | The server corrects illegal moves, for clients that say they understand it | Accepted |
| [ROBO-257](ROBO-257-report-guard-files-changed-through-bash.md) | The Claude Code hook reports guard files changed through Bash | Accepted (amended by ROBO-446) |
| [ROBO-018](ROBO-018-render-module-then-sdl-gpu.md) | Draw through an independent `engine/render` module, then move it to SDL_GPU | Accepted |
| [ROBO-155](ROBO-155-installer-without-privacy-link-and-server-list-option.md) | The Windows installer has no privacy link and no server list option; an upgrade keeps an old opt-out | Accepted |
| [ROBO-435](ROBO-435-driver-mipmaps-no-glu.md) | The driver makes the mipmaps, and nothing uses GLU | Superseded by ROBO-441 |
| [ROBO-441](ROBO-441-fixed-function-interface-on-sdl-gpu.md) | The game keeps its fixed-function calls; `engine/render` implements them on SDL_GPU | Accepted |
| [ROBO-442](ROBO-442-msaa-with-interface-on-pixel-edges.md) | Smooth the world with MSAA, and put interface rectangles on pixel edges | Accepted (amended by ROBO-467) |
| [ROBO-411](ROBO-411-udp-peer-limits.md) | The UDP layer limits peers and waiting packets | Accepted |
| [ROBO-411](ROBO-411-udp-peer-limits.md) | The UDP layer limits peers and waiting packets | Accepted (amended by ROBO-449) |
| [ROBO-404](ROBO-404-one-map-transfer-per-connection.md) | A connection has one map transfer, a new request replaces it | Accepted |
| [ROBO-396](ROBO-396-processes-on-one-host-share-the-lan-port.md) | babonet processes on one host share the LAN port | Accepted (macOS check amended by ROBO-461) |
| [ROBO-426](ROBO-426-the-proxy-names-browser-players.md) | The TLS proxy names each browser player's address; nobody else reaches the WebSocket port | Accepted |
| [ROBO-446](ROBO-446-agent-guard-checks-worktrees.md) | The agent guard checks the worktree a session works in | Accepted |
| [ROBO-449](ROBO-449-udp-limits-over-all-peers.md) | UDP limits over all peers, and LAN games only from the LAN port | Accepted |
| [ROBO-465](ROBO-465-modelled-ball-shells.md) | Balls are modelled shells with an aimed gun mount; the team picks the model, a tint the grip | Accepted |
| [ROBO-467](ROBO-467-centroid-only-off-the-middle.md) | At surface edges, take the mipmap from the pixel's middle; floor plates skip centroid | Accepted |
| [ROBO-469](ROBO-469-sun-rays-baked-at-sixteen-texels.md) | Wall shadows stay baked: 16 sun rays a texel, 16 texels a cell | Accepted |
| [ROBO-466](ROBO-466-menu-background-as-jpeg-frames.md) | Play the menu background as a file of JPEG frames decoded with stb_image | Accepted |
| [ROBO-474](ROBO-474-client-binary-is-roboviolence.md) | The client binary is `roboviolence`; its CMake target stays `bv2` | Accepted |
| [ROBO-475](ROBO-475-server-binaries-are-roboviolence-server-and-master.md) | The server binaries are `roboviolence-server` and `roboviolence-master`; hosts keep their paths | Accepted |
| [ROBO-476](ROBO-476-hidden-wall-props-leave-the-wall-top-plain.md) | Hidden wall-top props are dropped after placement, not re-picked | Accepted |
| [ROBO-480](ROBO-480-backlog-in-openboard.md) | The backlog is an OpenBoard project on the owner's Mac; the merging agent moves the item | Accepted |
| [ROBO-495](ROBO-495-master-hands-out-no-player-lists.md) | The master hands out no player or ban lists | Accepted |
| [ROBO-496](ROBO-496-store-package-from-the-windows-package.md) | The Microsoft Store package is an MSIX made from the Windows package, with the art and without servers | Accepted |
| [ROBO-512](ROBO-512-ci-tests-against-the-last-release.md) | CI tests each build against the last release: both sides play together, and Windows updates from it | Accepted |

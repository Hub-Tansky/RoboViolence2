# 0051: Keep release debug symbols privately, per tag in the rv2-docs vault

- Status: Accepted; binary names by [ROBO-474](ROBO-474-client-binary-is-roboviolence.md) and [ROBO-475](ROBO-475-server-binaries-are-roboviolence-server-and-master.md)
- Date: 2026-11-10
- Affects: ROBO-188, `CMakeLists.txt`, `packaging/split-symbols.py`, `.github/workflows/build.yml`, `game/src/CrashReport.cpp`, `docs/ops/runbook.md`

## Context
- Crash reports (ADR 0048) give module + offset per frame. Without the symbols of that exact build they can't be resolved, and release packages carry none.
- Owner (2026-11-07): the release pipeline keeps symbols privately: Windows PDBs, macOS dSYMs, Linux debug files with build IDs.
- Workflow artifacts of a public repo can be downloaded by any signed-in GitHub user, so they are not private. The public release is not either.

## Decision
- Release builds compile with debug info: `-g` (GCC, Clang); MSVC `/Z7` objects and `/DEBUG /OPT:REF /OPT:ICF`, which writes `<name>.pdb` next to each binary. Linux links with `--build-id`.
- `packaging/split-symbols.py` runs before `make-package.py` and moves the symbols of `bv2`, `bv2dedicated` and `bv2master` into `roboviolence2-<preset>-<version>-symbols.zip`: `.pdb`; `.dSYM` (`dsymutil`, then `strip -S`); Linux `.build-id/<xx>/<rest>.debug` (`objcopy --only-keep-debug`, `--strip-debug --add-gnu-debuglink`). Packages stay stripped.
- On a `v*` tag, each `build` job commits its zip to the private vault repo `Hub-Tansky/rv2-docs` at `30-dev/crash-debug/<tag>/` (owner, 2026-11-10), with the secret `SYMBOLS_TOKEN` (fine-grained, Contents write on rv2-docs only). The three jobs push to `main` with a rebase retry. Other runs split the symbols and drop them.
- macOS crash reports add `load address` (`_dyld_get_image_header(0)`), the main image's ASLR slide for `atos -l`.
- Resolving a report: `docs/ops/runbook.md` "Crash reports".

## Consequences
- The owner adds the `SYMBOLS_TOKEN` repo secret once; a tag build fails at "Store symbols privately" without it.
- The vault grows by the three zips per tag (tens of MB; about 28 MB for macOS at 0051's commit) and every clone of it, including the owner's Obsidian Git sync, carries them. Prune old tags' folders when they no longer matter; history keeps them until rewritten.
- Release builds take longer to link, and `dsymutil` adds about a minute on macOS.
- The `.exe` keeps the path of its `.pdb` from the runner (`D:\a\...`), which is not private.
- Rejected: Actions artifacts (public to signed-in users), a separate private repo with releases (no git growth, but one more repo; the owner chose the vault), a cloud bucket (an account and keys for one zip per tag), and Sentry debug files (ROBO-187, not adopted; it can upload the same zip later).

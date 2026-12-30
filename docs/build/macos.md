# macOS (12+, Apple silicon)

Common steps (game data, ports, playing a local game): [README.md](README.md).

## Install from a release

1. Download `roboviolence2-macos-arm64.dmg` from the [releases](https://github.com/Hub-Tansky/RoboViolence2/releases), open it and drag **Robo Violence 2** to Applications (the image holds only the app; [ADR 0030](../decisions/0030-app-icon-and-dmg-layout.md)).
2. It is unsigned, so the first start is blocked: open System Settings → Privacy & Security and click **Open Anyway** (or run `xattr -dr com.apple.quarantine "/Applications/Robo Violence 2.app"`).
3. The first start downloads the art pack. The servers are not in the disk image: download `roboviolence2-macos-arm64.zip` from the same release and follow the next section.

## Use a downloaded package

1. Unzip `roboviolence2-macos-arm64.zip` (from a release or a CI run).
2. The build is unsigned, so Gatekeeper blocks it. Clear the quarantine flag once:

   ```bash
   xattr -dr com.apple.quarantine roboviolence2-macos-arm64
   ```

3. In that folder, run each in its own Terminal tab: `./run-server.sh`, then `./run-client.sh connect 127.0.0.1`. Add `./run-master.sh` only for the server browser ([README](README.md#playing-a-local-game)).

The package's own `main/` copies (one in `Robo Violence 2.app/Contents/Resources/` for the client, one in the folder for the servers) hold the base pack (generated placeholders and the game's own maps), launch scripts and languages; the art pack the client downloads stacks over the placeholders.

## Test a pull request's build

CI builds no macOS package for a PR ([ADR ROBO-268](../decisions/ROBO-268-macos-builds-on-main-and-nightly.md)). Build the branch in its own worktree, from an existing clone that is set up as in [Build from source](#build-from-source):

```bash
git fetch origin <branch>
git worktree add --detach ../rv2-pr<N> FETCH_HEAD && cd ../rv2-pr<N>
cmake --preset macos-arm64-release && cmake --build --preset macos-arm64-release
build/macos-arm64-release/runtime/roboviolence.app/Contents/MacOS/roboviolence
```

`macos` runs (on `main`, `release/**` and nightly) and a tag's `build` run upload `roboviolence2-macos-arm64.dmg` and `.zip` as artifacts. `gh run download` can't fetch them (they are uploaded unzipped, `archive: false`); fetch one through the API instead:

```bash
gh api repos/Hub-Tansky/RoboViolence2/actions/runs/<run id>/artifacts --jq '.artifacts[] | "\(.id) \(.name)"'
gh api repos/Hub-Tansky/RoboViolence2/actions/artifacts/<artifact id>/zip > roboviolence2-macos-arm64.dmg
```

For the servers, fetch the `.zip` artifact the same way into `roboviolence2-macos-arm64.zip` and follow [Use a downloaded package](#use-a-downloaded-package). Run the app from the mounted image or a folder of its own; copying it to `/Applications` replaces your installed version.

## Build from source

Prerequisites, with [Homebrew](https://brew.sh):

```bash
brew install cmake ninja autoconf autoconf-archive automake libtool pkg-config pre-commit
```

vcpkg, once (any folder works; `VCPKG_ROOT` must point to it):

```bash
git clone https://github.com/microsoft/vcpkg "$HOME/vcpkg"
```

```bash
"$HOME/vcpkg/bootstrap-vcpkg.sh"
```

Add `export VCPKG_ROOT="$HOME/vcpkg"` to `~/.zshrc`. The preset fails without it.

Build, from the repository root:

```bash
tools/setup-dev.sh
```

```bash
cmake --preset macos-arm64
```

```bash
cmake --build --preset macos-arm64
```

`tools/setup-dev.sh` runs once per clone and activates the commit hooks. The hooks run `pre-commit` (`.pre-commit-config.yaml`); don't run `pre-commit install`, it refuses because `core.hooksPath` is set.

## Output

`build/macos-arm64/runtime/`:

- `roboviolence.app`: the client (CMake target `bv2`). The build links `Contents/Resources/main` to `runtime/main` and signs the bundle ad hoc.
- `roboviolence-server`, `roboviolence-master`: the servers. Run them from `runtime/`.

## Run

```bash
build/macos-arm64/runtime/roboviolence.app/Contents/MacOS/roboviolence
```

Starting the binary directly shows its log in the terminal. `open roboviolence.app` hides the log and drops environment variables, so use it only when nothing goes wrong.

```bash
cd build/macos-arm64/runtime && ./roboviolence-server CTF
```

## Troubleshooting

| Symptom | Fix |
|---|---|
| `Could not find toolchain file` / vcpkg errors at configure | `VCPKG_ROOT` is unset or wrong in this shell |
| Black window or immediate exit | Start the binary from Terminal and read the log |
| Placeholder graphics | The art pack is not installed yet: it downloads on start unless `--no-art-download` turned it off (delete `art-download-off` in the user folder) or the download failed (it retries on the next start) |
| "app is damaged" on a downloaded zip | Run the `xattr` command above |

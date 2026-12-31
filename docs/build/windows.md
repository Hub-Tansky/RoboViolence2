# Windows 10 22H2+ and Windows 11 (x64)

Common steps (game data, ports, playing a local game): [README.md](README.md).

Minimum: Windows 10 22H2 ([ADR 0012](../decisions/0012-windows-10-22h2-minimum.md)). Servers verified by a person on Windows 10 22H2 (Phase B step 2a); the client not yet; CI builds and tests on `windows-2025` (Windows Server 2025, the Windows 11 24H2 generation), so Windows 10 runtime behaviour is covered only by that person's runs. Report anything that differs.

The client needs a GPU with Direct3D 12 at feature level 11_0 (Intel Haswell, 2013, or newer) or with Vulkan. Without one Windows draws in software, which is slow. The servers don't need a GPU.

## Install from a release

Download `roboviolence2-win-x64-msvc-setup.exe` from the [releases](https://github.com/Hub-Tansky/RoboViolence2/releases) and run it. It is unsigned: on the SmartScreen warning choose **More info → Run anyway**. It installs for your user only (no admin) and adds a Start-menu entry; the first start downloads the art pack. Upgrades keep the master's `master.db` and `web.db`; the uninstaller leaves them in the install folder.

## Use a downloaded package

1. Extract `roboviolence2-win-x64-msvc.zip` (right-click → Extract All).
2. Double-click `run-server.cmd`, then `run-client.cmd` (`run-master.cmd` only for the server browser, see [README](README.md#playing-a-local-game)). The builds are unsigned: on the SmartScreen warning choose **More info → Run anyway**.
3. Allow the servers through Windows Defender Firewall when asked (private networks), so other machines can join.
4. To join from a terminal: `run-client.cmd connect 127.0.0.1`.

## Microsoft Store package

CI's `store-package` job builds `store-roboviolence2-x64.msix` from the Windows package on every run ([ADR ROBO-496](../decisions/ROBO-496-store-package-from-the-windows-package.md)). It is an artifact of the run, not a release file. It is unsigned, so Windows doesn't install it as it is; the job installs and starts a copy signed with a throwaway certificate.

To build it from a downloaded package (needs the Windows SDK; downloads the art pack unless `--art <archive>` names it):

```powershell
python packaging\make_msix.py roboviolence2-win-x64-msvc.zip out v0.1.0
```

Before the first submission, copy the name, publisher and publisher display name from Partner Center (**Product identity**) into [`packaging/windows/store.json`](../../packaging/windows/store.json). It holds test values until then. Submit only packages built from a `v*` tag without a suffix: `v0.1.0-rc1` and `v0.1.0` get the same package version.

## Build from source

Prerequisites:

- Visual Studio 2022 Build Tools with **Desktop development with C++** (MSVC, Windows SDK).
- CMake 3.25+, Ninja and Python 3, for example `winget install Kitware.CMake Ninja-build.Ninja Python.Python.3.12`.
- For commits: `pip install pre-commit` (the commit hooks run it).
- Git.

vcpkg, once, in PowerShell:

```powershell
git clone https://github.com/microsoft/vcpkg $HOME\vcpkg
```

```powershell
& $HOME\vcpkg\bootstrap-vcpkg.bat
```

```powershell
setx VCPKG_ROOT "$HOME\vcpkg"
```

Open a new **Developer PowerShell for VS 2022** (it sets up MSVC), then from the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File tools\setup-dev.ps1
```

```powershell
cmake --preset win-x64-msvc
```

```powershell
cmake --build --preset win-x64-msvc
```

## Output and run

`build\win-x64-msvc\runtime\` holds `roboviolence.exe` (CMake target `bv2`), `roboviolence-server.exe`, `roboviolence-master.exe` and `main\`.

```powershell
cd build\win-x64-msvc\runtime; .\roboviolence-server.exe CTF
```

```powershell
build\win-x64-msvc\runtime\roboviolence.exe
```

## Troubleshooting

| Symptom | Fix |
|---|---|
| `cl.exe` not found, or the wrong compiler at configure | Use the Developer PowerShell for VS 2022 |
| vcpkg errors at configure | `VCPKG_ROOT` is unset in this window: open a new one after `setx` |
| "Windows protected your PC" | SmartScreen: **More info → Run anyway** |
| "running scripts is disabled on this system" | Windows blocks `.ps1` files by default: use the `-ExecutionPolicy Bypass -File` form above |
| "Error starting the graphics device" | No Direct3D 12 or Vulkan: install the GPU vendor's driver (see the requirement above) |
| Placeholder graphics | The art pack is not installed yet: it downloads on start unless `--no-art-download` turned it off (delete `art-download-off` in the user folder) or the download failed (it retries on the next start) |

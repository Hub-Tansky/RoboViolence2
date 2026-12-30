# Robo Violence 2
Robo Violence 2 is a free top-down multiplayer arena shooter. Players drive armed balls through small arenas and play deathmatch, team deathmatch and capture the flag against each other. 

One codebase for Windows, macOS and Linux, plus game servers hosted by us or other players. No microtransactions, ads or tracking.

## Credits
Robo Violence 2 is built on the GPLv3 source release of **BaboViolent 2**: [github.com/Daivuk/BaboViolent2](https://github.com/Daivuk/BaboViolent2). It is not affiliated with or endorsed by its authors. Big thanks to authors and to everyone who made BaboViolent 2 possible.

The GPL covers the code only. The original assets (maps, models, textures, sounds, music, fonts), the non-English translations and the name "BaboViolent 2" are not part of this project and are not redistributed here. Robo Violence 2 has its own art, sounds and maps; the original data is not supported ([ADR ROBO-278](docs/decisions/ROBO-278-drop-bv2-asset-compatibility.md)).

## License
- Code and the free placeholder pack: GPLv3 ([LICENSE.txt](LICENSE.txt)); the pack's Teko font: OFL-1.1 ([content/fonts/OFL.txt](content/fonts/OFL.txt)), its menu background by [The Tella Team](https://www.tella.com/animated-background): CC0 1.0.
- Art: the game downloads its art pack from [Hub-Tansky/rv2-art](https://github.com/Hub-Tansky/rv2-art) on first start. The art is proprietary, under the [Robo Violence 2 Art Licence](packaging/legal/LICENSE-ART.txt), and is not in this repository or the packages ([NOTICE.txt](NOTICE.txt)).
- The name "Robo Violence 2" and its logo are trademarks of Piotr Pełzowski ([TRADEMARKS.md](packaging/legal/TRADEMARKS.md)).

## Supported platforms

- Windows 10 22H2 or later (x64)
- macOS 12 or later with Apple Silicon (M1 or newer).
- Linux x64 with glibc 2.39 or newer: Linux Mint 22, Ubuntu 24.04, Debian 13 or later.

Download a package from CI or build from source: [docs/build/](docs/build/README.md) ([macOS](docs/build/macos.md), [Linux](docs/build/linux.md), [Windows](docs/build/windows.md)).

A source build fetches the game's art pack into its build folder; `-DRV2_ASSETS=robo_art|url|none` (with `-DRV2_ASSETS_URL=` for `url`) chooses what it fetches ([details](docs/build/README.md#game-data)).

## Where to read more
- [AGENTS.md](AGENTS.md): project rules for fellow robots, agents and even human contributors
- [Issues](https://github.com/Hub-Tansky/RoboViolence2/issues): bug reports and feature requests (public intake); the backlog lives in a private repo
- [ARCHITECTURE.md](ARCHITECTURE.md): architecture index
- Community channel for direct feedback: https://discord.gg/qdMpXmJHdh 
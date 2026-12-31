# Server runbook

Hosting the game server and the master server as containers (Phase B step 11). Images: `packaging/docker/Dockerfile` (targets `server` and `master`); example: `packaging/docker/compose.example.yml`.

## Images

| Image | Process | Port | Volume |
|---|---|---|---|
| `ghcr.io/hub-tansky/roboviolence2-server` | `roboviolence-server CTF` (service `server`), `roboviolence-server TDM` (service `tdm`), `roboviolence-server FFA` (service `ffa`) | TCP and UDP 3333 (CTF), 3334 (TDM), 3335 (FFA) | `/var/lib/bv2`: saved config, `roboviolence.db`, logs, downloaded maps; one volume per server (`server-data`, `tdm-data`, `ffa-data`) |
| `ghcr.io/hub-tansky/roboviolence2-master` | `roboviolence-master` | TCP 10207 | `/var/lib/bv2`: `master.db` (bans), `web.db` (game list), seeded on first start |

- CI pushes multi-arch (amd64, arm64) `latest` and the commit SHA from `main`, and the version from a `v*` tag. GHCR packages start private: make them public, or `docker login ghcr.io` with a token that can read packages.
- Both run as uid 10001. A local build follows the host (amd64 or arm64). The game data in the image is the generated placeholder set plus the game's own maps (`content/maps`, [ADR 0054](../decisions/0054-game-ships-its-own-maps.md)), which the CTF, TDM and FFA services play. The original BV2 data is unsupported ([ADR ROBO-278](../decisions/ROBO-278-drop-bv2-asset-compatibility.md)); `BV2_DATA_DIR` accepts only a pack with `main/pack.tsv` ([ADR ROBO-279](../decisions/ROBO-279-remove-bv2-data-paths.md)).
- Build locally instead: `docker compose -f packaging/docker/compose.example.yml build`.

## Game servers

The compose example runs three game servers from the same image and the same env file: `server` (CTF, `content/LaunchScript/CTF.cfg`), `tdm` (TDM, `TDM.cfg`) and `ffa` (free for all, `FFA.cfg`). They differ only in the launch script, the port and the volume. All register with the master; with `BV2_PUBLIC_ADDRESS` set, the master lists them under that address, told apart by port.

- Another mode or a second server of one mode: copy the `tdm` service (it builds on the `x-game-server` anchor), give it its own launch script (with its own `sv_port`), port, volume and `BV2_HEALTH_PORT`, add a `handle_path` route for its admin API to the Caddyfile and an entry to `GAME_SERVERS` in `tools/staging/deploy.sh`. Open its TCP and UDP port on the host firewall and the provider's firewall, on staging and production ([Ports](#ports)), and add an uptime monitor for its TCP port.
- `BV2_HEALTH_PORT` (default 3333) only tells the image's healthcheck which port to watch: set it to the launch script's `sv_port`, or the container stays unhealthy.

## Secrets

- Never in the compose file, the image or the repository ([config/README.md](../../config/README.md)). Keep them in an env file outside the repository, readable only by you, and pass it with `--env-file` (in every command below, after `-f ...`):

  ```
  BV2_SV_PASSWORD=
  BV2_ADMIN_USER=
  BV2_ADMIN_PASS=
  BV2_MASTER_BAN_PASS=
  BV2_PUBLIC_ADDRESS=
  ```

- The server reads `BV2_SV_PASSWORD` (join password), `BV2_ADMIN_USER` (`zsv_adminUser`, the in-game admin login name; empty keeps `roboviolence.cfg`'s), `BV2_ADMIN_PASS` (`zsv_adminPass`; in-game admin login needs 15 characters or more; five failures disconnect, and from five failures an IP waits 60 s, doubling with each failure after a lock up to an hour; it resets an hour after the last failure or lock ends) and `BV2_MASTER_SERVERS` and never saves them (ADR 0007). Empty means none, except `BV2_MASTER_SERVERS`: unset, the server lists itself on the public master `master.roboviolence.com:10207`; `none` lists it nowhere (ADR 0028).
- `BV2_SV_BOTS` (not a secret; compose default 0, staging and prod env files set 8, staging first): `sv_bots`, the target population bots fill each game server to (ADR 0049). `set sv_bots N` in the console or admin API changes it until restart. Bots count in the browser's player count; `/status` adds `humans N`, and `deploy.sh` waits for 0 humans.
- `BV2_WEBSOCKET_PORT` (not a secret; default 0, off): `8081` lets browser players in through the TLS proxy at `/play` (CTF), `/tdm/play` and `/ffa/play`. The host name needs an A record and no AAAA record ([ADR ROBO-426](../decisions/ROBO-426-the-proxy-names-browser-players.md)).
- `BV2_PUBLIC_ADDRESS`: the server's public IPv4, listed by the master instead of the compose network address (ADR 0022).
- `BV2_MASTER_BAN_PASS` (master, 15 characters or more): needed for `cacheban`/`cacheunban`; empty or shorter refuses them. It never crosses the network: the game server signs each ban with an HMAC keyed by it, which the master accepts within 5 minutes (ADR 0038).
- In-game admin login needs both the user and the password: `admin <user> <password>` in the client console, then `- <command>`. Without a user from the env or any config layer (`roboviolence.cfg`, `config/local/*.cfg`, `--config`), only the admin API works.
- Other settings: `name value` lines (no `set`), e.g. `sv_maxPlayer 12`, in `roboviolence.cfg` in the server volume (an old `bv2.cfg` there is copied to it on the first start, ADR ROBO-281), or in a file passed with `--config <file> CTF` (name the launch script too). The launch script sets no secrets, so these and the environment values stay. `cl_masterServers` in `roboviolence.cfg` is ignored (ADR 0028): use `BV2_MASTER_SERVERS` or `--config`.

## Run

From the repository root (or the folder holding the compose file):

| Task | Command |
|---|---|
| Start | `docker compose -f packaging/docker/compose.example.yml --env-file ~/bv2-secrets.env up -d` |
| Status, health | `docker compose -f packaging/docker/compose.example.yml ps` |
| Logs | `docker compose -f packaging/docker/compose.example.yml logs -f server` (CTF), `... logs -f tdm` or `... logs -f ffa` |
| Server console | `docker attach roboviolence2-server-1` (CTF), `roboviolence2-tdm-1` or `roboviolence2-ffa-1`; detach with Ctrl-P Ctrl-Q; `quit` stops the server |
| Stop | `docker compose -f packaging/docker/compose.example.yml stop` (`init: true` forwards the signal) |
| Upgrade | `docker compose -f packaging/docker/compose.example.yml pull`, then Start again |
| One commit | `BV2_IMAGE_TAG=<sha>` before any command above pins both images to that `main` commit (multi-arch), `BV2_IMAGE_TAG=<version>` (e.g. `v0.1.0`) to that release; default `latest` |
| Deployed commit | `curl -k https://localhost:8443/deployed`: `srv/deployed` beside the compose file, written by the staging deploy agent ([tools/staging/](../../tools/staging/README.md)); 404 otherwise |

- A client connects with `connect <host> 3333 <password>` (CTF), `3334` (TDM) or `3335` (FFA). The client's server browser uses the public master by default; for another master, set the client's `BV2_MASTER_SERVERS=<host>:10207`.
- Upgrades across a protocol version (`GAME_VERSION_SV/CL`) need new clients too. Master and game servers share the master protocol, which has no version: upgrade them together.

## Shared bans

`cacheunban <BV2_MASTER_BAN_PASS> <ID>` needs the ban's ID. The master doesn't send its ban list (ADR ROBO-495): read it on the master's host.

```sh
sudo python3 -c "import sqlite3; db = sqlite3.connect('file:/var/lib/docker/volumes/roboviolence2_master-data/_data/master.db?mode=ro', uri=True); db.text_factory = bytes; [print(*r) for r in db.execute('select ID, Nick, IP, Duration from BanList order by ID')]"
```

Each line is ID, nickname, IP and days (0 = forever). Nicknames and IPs print as `b'...'`, because nicknames are raw game bytes, not UTF-8.

## Ports

Open inbound TCP and UDP 3333 (CTF), 3334 (TDM) and 3335 (FFA), and TCP 10207 (master) on the host firewall; TCP `BV2_ADMIN_PORT` only for remote admins and browser players (8443; 443 for a public name). Game traffic is TCP; UDP on the game port only answers the server browser's ping (without it the browser shows `???`). Check it from another machine: `tools/babonet-ping.py <host> <port>`. Never publish the admin API port (8080) or the WebSocket port (8081).

## Remote admin

Each game server's admin API ([ADR 0015](../decisions/0015-admin-http-api-behind-tls-proxy.md)) is reachable only through the `admin-proxy` service (Caddy), which terminates TLS on `BV2_ADMIN_PORT` (default 8443). CTF answers at `/`, TDM at `/tdm/` (`/tdm/status`, `/tdm/command`), FFA at `/ffa/`; all take the same token.

- Token: the admin password, `BV2_ADMIN_PASS` in the env file. Empty refuses every request.
- Certificate: for `localhost`, Caddy's own CA (`curl -k`, or trust the root in the `caddy-data` volume). For a public name, set `BV2_ADMIN_HOST` and `BV2_ADMIN_PORT=443` in the env file; Caddy fetches a certificate (TLS-ALPN challenge on 443).

| Task | Command |
|---|---|
| Status | `curl -k -H "Authorization: Bearer $BV2_ADMIN_PASS" https://localhost:8443/status` |
| A console command | `curl -k -H "Authorization: Bearer $BV2_ADMIN_PASS" --data 'kick Tester' https://localhost:8443/command` |
| TDM, FFA status | `curl -k -H "Authorization: Bearer $BV2_ADMIN_PASS" https://localhost:8443/tdm/status` (`/ffa/status`) |
| Audit log | `docker compose -f packaging/docker/compose.example.yml exec server tail /var/lib/bv2/admin-audit.log` (`exec tdm`, `exec ffa`) |

- The reply to a command is the console lines it printed. `restart`, `disconnect`, `host` and `connect` are refused (they rebuild the server). Each source may send 5 requests at once, then 1 a second (429 beyond).
- `admin-audit.log` (in the server volume): one line per request (also refused, limited, too large and timed-out ones) with UTC time, source, result and command; secrets are masked. A command is logged before it runs. Lines older than 90 days are dropped (privacy policy, [ADR 0034](../decisions/0034-player-data-retention-and-privacy-policy.md)).
- The source is the client address Caddy reports; the server believes `X-Forwarded-For` only from `BV2_ADMIN_API_PROXY` (`admin-proxy`).
- The old UDP remote admin (`RA_*`) was removed in Phase C step 6.

## Master address

The master lists each game server at the address its connection comes from. In compose that is the container's internal address: set `BV2_PUBLIC_ADDRESS` so remote clients can join from the browser. Both servers take it from the same env file ([ADR 0022](../decisions/0022-advertised-server-address.md)).

## Backups

The volumes hold all state: back up `master-data` (global bans), `server-data`, `tdm-data` and `ffa-data` (config, `roboviolence.db`, local bans in `banlist.tsv`, which expire after `sv_banDays`, default 365), and `caddy-data` (the admin certificate and its key). For example:

```
docker run --rm -v roboviolence2_master-data:/data -v "$PWD":/backup ubuntu:24.04 tar -czf /backup/master-data.tgz -C /data .
```

Restore by extracting into the volume before `up`.

## Production

Releases pin production as one step of the release procedure (`20-product/releases/release.md` in the private vault repo rv2-docs, ADR 0044). Production runs the same compose file and the same deploy agent as staging ([tools/staging/](../../tools/staging/README.md)), by hand. The host's address, provider and access stay in the owner's private Obsidian vault (`RoboViolence2/prv_wiki/docs_restricted/prod/`), never in the repo.

- **Pinned, by hand.** No cron. The owner deploys one `main` commit (a release commit once releases carry server images) with `--sha <full sha>`, which pins the images and the compose file to it. Rolls back on failure like staging.
- **Never over a game, and no retry.** While anyone plays on any game server, a run deploys nothing and exits 0 (the log line says `waits`); without cron nothing retries. Run it again later, or add `--force` for an urgent fix or rollback. `/deployed` is the only success signal: check it after every run.
- **Own label.** `RV2_DEPLOY_LABEL=prod` gives notifications `RV2 prod ...`, state in `/var/lib/rv2-prod` and the env file `/etc/rv2-prod.env`, so staging's state is never touched. A wrapper that sets `RV2_STAGING_ROOT` and `RV2_STAGING_ENV` instead still finds the right files but notifies as `staging`: replace both with `RV2_DEPLOY_LABEL=prod`.
- **Env file.** As for staging, plus `BV2_MASTER_BAN_PASS`; `BV2_ADMIN_HOST` is the public admin name and `BV2_ADMIN_PORT=443`; `BV2_PUBLIC_ADDRESS` is the host's IPv4. Mode 600, only on the host.
- **The agent itself** is the `deploy.sh` downloaded at install. Update it deliberately (download it again from the commit you deploy) when `tools/staging/deploy.sh` changes.

Install (a new or failover host): the staging README's [By hand](../../tools/staging/README.md#install) steps with `rv2-prod` in place of `rv2-staging` in every path, `<full sha>` in place of `main` in the download URL, and no cron line (no `cloud-init.yml`, no `rv2-staging-setup`: both install cron and deploy the newest `main`). Open TCP 443, 3333, 3334, 3335, 10207 and UDP 3333, 3334, 3335. Deploy with `RV2_DEPLOY_LABEL=prod /opt/rv2-prod/deploy.sh --sha <full sha>` (a one-line wrapper holding that prefix is fine; on the current host it is `rv2-prod-deploy`).

| Task | Do |
|---|---|
| Deploy a commit | `RV2_DEPLOY_LABEL=prod /opt/rv2-prod/deploy.sh --sha <full sha>` (a `main` or `release/**` commit, ADR 0061), then check `https://<admin host>/deployed` and that the master lists every game server |
| Roll back | the same with the previous full SHA: the second-to-last `pass` row of `/var/lib/rv2-prod/state.tsv` (`deployed` holds the running one); `--force` if players are on |
| Add a game server | as in [Game servers](#game-servers) |
| Fail over to another host | install as above, restore the latest backup into the volumes and `/etc/rv2-prod.env`, set the new `BV2_PUBLIC_ADDRESS`, deploy the same SHA, then point the `master` and `admin` DNS records at it. The restored `caddy-data` carries the admin certificate, so verify passes before DNS moves; if it has expired, point `admin` first and deploy again |

Backups: a nightly job copies `/etc/rv2-prod.env` and every `roboviolence2_*` volume off the host (see [Backups](#backups) for what they hold); restore one snapshot to a scratch folder now and then to prove it works.

Health: install `tools/staging/health-watch.sh` from the same commit as `deploy.sh`, into the same folder (it reads `deploy.sh` beside it), with a cron line for the deploy user: `* * * * * RV2_DEPLOY_LABEL=prod /opt/rv2-prod/health-watch.sh >>/var/lib/rv2-prod/health.log 2>&1`. It sends `RV2 prod unhealthy` with the bad or missing services within about two minutes, and `RV2 prod healthy again` after. An outside monitor still checks the public ports.

## Crash reports

A player's `crash-*.txt` (ADR 0048) names its version on the first line. Unzip `roboviolence2-<preset>-<tag>-symbols.zip` for that tag and platform from the private vault rv2-docs, `30-dev/crash-debug/<tag>/` (ADR 0051). The tag is `v` plus that version. Frames from a `0.0.0-dev` build have no stored symbols. Up to v0.0.9 the programs are `bv2`, `bv2dedicated` and `bv2master` (ADRs ROBO-474, ROBO-475).

| Platform | Frame looks like | Resolve |
|---|---|---|
| Linux | `roboviolence(+0x1a2b3) [0x...]` | `addr2line -Cfie .build-id/<xx>/<rest>.debug 0x1a2b3`; the build ID is `readelf -n roboviolence` of the packaged binary, or take the only `.debug` whose name matches it |
| macOS | `roboviolence  0x0000000104f2c0e8 ...`, plus `load address 0x...` on line 2 | `atos -o roboviolence.dSYM/Contents/Resources/DWARF/roboviolence -arch arm64 -l <load address> 0x0000000104f2c0e8` |
| Windows | `roboviolence.exe+0x1234` | `cdb -z roboviolence.exe -y <unzipped dir> -c "ln roboviolence+0x1234; q"` with the packaged `roboviolence.exe` (WinDbg: same `ln`) |

## Without compose

`docker run` needs `--init` (stop signals) and `-it` (the console): `docker run -d -it --init -p 3333:3333 -p 3333:3333/udp -v bv2-server:/var/lib/bv2 ghcr.io/hub-tansky/roboviolence2-server`.

# ROBO-155: Drop the privacy link and the server list option from the Windows installer

- Status: Accepted
- Date: 2026-12-28
- Affects: ROBO-155, `packaging/windows/roboviolence2.iss`, `packaging/l10n/`; amends [ADR 0034](0034-player-data-retention-and-privacy-policy.md) (its Windows installer point)

## Context
- The installer linked the privacy policy on every page and had a "Don't contact the public server list" task. Both were there for SignPath Foundation's terms ([ADR 0034](0034-player-data-retention-and-privacy-policy.md)), and SignPath rejected the project in October 2026.
- The task wrote `config/local/no-master.cfg` (`cl_masterServers "none"`); installing without it deleted the file.

## Decision
The installer has neither. It no longer writes or deletes `no-master.cfg`, so an upgrade over an install that turned the list off keeps it off. The uninstaller still removes the file.

## Consequences
- The privacy policy stays linked in the footer of every website page and in the `.deb` description.
- A player turns the list off with a `config/local/*.cfg` file or `BV2_MASTER_SERVERS=none` ([config/README.md](../../config/README.md)). Deleting `no-master.cfg` turns it on again; reinstalling no longer does.
- Rejected: deleting `no-master.cfg` on upgrade, as the old installer did without the task: it would contact the master for a player who chose not to.

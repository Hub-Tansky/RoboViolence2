# Triage labels

The five roles use their default names as labels on GitHub issues, the public intake. If a label is missing, create it with `gh label create <name>` before applying it. Scope items have their own labels in OpenBoard; see [issue-tracker.md](issue-tracker.md).

| Label | Meaning | Effect in OpenBoard |
|---|---|---|
| `needs-triage` | Owner needs to evaluate the issue | none yet |
| `needs-info` | Waiting on the reporter | none yet |
| `ready-for-agent` | Fully specified, an agent can do it | New item in Backlog whose notes link the issue; the owner moves it to NEXT |
| `ready-for-human` | Needs the owner (e.g. a player-visible change, hosts, accounts) | New item in Backlog, label `Waiting on me`, whose notes link the issue |
| `wontfix` | Will not be done | close the issue as not planned; no scope item |

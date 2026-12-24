# ROBO-193: osv-vcpkg skips reviewed findings until a review date

- Status: Accepted
- Date: 2026-12-24
- Affects: `tools/osv-vcpkg.py`, `tools/osv-ignore.json`; ROBO-193

## Context
- The weekly `osv-vcpkg` run failed on all 10 scheduled runs from 2026-10-20 to 2026-12-22, so a new finding would not have stood out.
- expat (9 CVEs) comes in through sdl3 -> dbus and serves only `dbus-daemon`. stb's CVE-2026-102804 is in `stb_hexwave.h`, which no source includes. Link maps of the Linux release `bv2`, `bv2dedicated` and `bv2master` contain neither ([run 51647896297](https://github.com/Hub-Tansky/RoboViolence2/actions/runs/51647896297)); the client loads the player's system `libdbus-1.so.3` at run time. sdl3 pulls dbus in on Linux only.
- A newer vcpkg baseline does not clear them: 6 of the 9 expat CVEs also affect 2.11.0, the newest release, and the stb one has no fix.
- dbus, gperf, libcap and libmount were `NOT CHECKED` (no GitHub source in their SPDX file), which fails the run as well.

## Decision
`tools/osv-ignore.json` lists reviewed findings by port and OSV id, with a reason and a `review_by` date. The run prints them as ignored and passes; after `review_by` the entry stops counting and the run fails again. The four unchecked ports are resolved to their upstream repositories and tags (`TARBALLS`, any `git+https` source).

## Consequences
- A new id in an ignored port still fails the run. Add an entry only after checking that no shipped binary contains the code (`grep`, link map).
- Each entry costs one review by its date.
- Rejected: moving the baseline (does not fix them); ignoring a whole port (hides new findings); entries without a date (nobody would look again); skipping ports that could not be checked (hides them).

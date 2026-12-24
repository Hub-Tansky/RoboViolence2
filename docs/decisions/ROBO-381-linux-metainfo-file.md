# ROBO-381: One committed MetaInfo file for every Linux package

- Status: Accepted
- Date: 2026-12-24
- Affects: `packaging/linux/`, `packaging/l10n.py`, `CMakeLists.txt`, `build.yml` (`deb-check`); ROBO-381, ROBO-052 (Flathub); builds on [ROBO-320](ROBO-320-installer-and-store-texts.md) and [ROBO-378](ROBO-378-linux-app-id-com-roboviolence.md)

## Context
- Flathub and Linux software centres build the store page from an AppStream MetaInfo file ([Flathub guidelines](https://docs.flathub.org/docs/for-app-authors/metainfo-guidelines)).
- `store.pot` already holds the summary, long description and features, with 13 translations.

## Decision
- `packaging/linux/com.roboviolence.RoboViolence2.metainfo.xml` is committed and installed to `share/metainfo`. `python3 packaging/l10n.py` rewrites `<summary>` and `<description>` from `store.pot` and each `store.po`; test `installer_l10n` fails when they are stale. The rest is edited by hand.
- A translated long text with another number of paragraphs than the English stays out: MetaInfo pairs translations by paragraph.
- `project_license` names the art licence and the font and sound licences, so the store does not present the game as all free software.
- The age rating (OARS) is the owner's answer (2026-12-24). The brand colours are a light and a dark tone of the menu's amber, both clear of the dark icon.
- No `<requires><internet>`: the game starts offline, and a package can hold the art (ADR ROBO-380).
- The screenshots are at `roboviolence.com/img/art/store/` ([rv2-website](https://github.com/Hub-Tansky/rv2-website)): stores download them by address, and the art licence keeps them out of this repository. A changed screenshot gets a new file name.
- `deb-check` runs `appstreamcli validate --strict` on the installed file.

## Consequences
- Each release adds a `<release>` entry before the tag. `v0.*` releases have `type="development"`.
- Rejected: writing the file at install time (a plain `cmake --install` would miss it, as in ROBO-320); gettext's `itstool` (a second translation toolchain).

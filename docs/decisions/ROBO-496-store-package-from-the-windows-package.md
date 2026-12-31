# ROBO-496: The Microsoft Store package is made from the Windows package, with the art and without servers

- Status: Accepted
- Date: 2026-12-31
- Affects: `packaging/make_msix.py`, `packaging/windows/`, `.github/workflows/build.yml`; ROBO-493

## Context
- The Store takes games only as a Store package type and updates them itself ([policy 10.2.5](https://learn.microsoft.com/en-us/windows/apps/publish/store-policies)).
- That policy also covers "in-product offerings". It doesn't say whether the art pack's first-run download counts.
- A package version can't start with 0 and must end in 0 ([version rules](https://learn.microsoft.com/en-us/windows/apps/publish/publish-your-app/msix/app-package-requirements)). Releases are still 0.x.

## Decision
- `packaging/make_msix.py` repacks the released Windows `.zip`, so Store and website players run the same `roboviolence.exe`.
- The owner's choice (2026-12-31): the pinned art pack is inside, in `packs/robo_art` (the lookup of [ADR ROBO-380](ROBO-380-package-can-hold-the-art-pack.md)), and the servers and their databases stay out. The files to take are listed by name, so a new file in the `.zip` doesn't slip in.
- Release `vX.Y.Z` is package version `X+1.Y.Z.0`. It rises with every release, through 1.0 too. A tag with a suffix (`v0.1.0-rc1`) has the version of its final release and is never submitted.
- The package is unsigned; the Store signs it. The identity is in `packaging/windows/store.json`, with test values until the developer account exists.
- The CI job is separate and the release job doesn't wait for it. The `.msix` is an artifact of the run only.

## Consequences
- On a PC with the website version's user folder, the Store game uses that folder: in the CI check `console.log` was written there. Without one, Windows puts the files the game creates in the package's own folder and deletes them on uninstall ([Microsoft](https://learn.microsoft.com/en-us/windows/msix/desktop/desktop-to-uwp-behind-the-scenes); not tried yet).
- An updater (ROBO-490) must be off in this package.
- Rejected: a second Windows build with a Store flag (another binary to test); `X.Y.Z.0` from 1.0 on only (no Store release before 1.0); a build number as version (says nothing about the release).

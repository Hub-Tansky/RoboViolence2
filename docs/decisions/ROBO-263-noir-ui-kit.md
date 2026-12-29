# ROBO-263: One drawing kit styles every menu control; legacy pages keep their layout

- Status: Accepted; amended by [ROBO-391](ROBO-391-png-and-teko-in-the-base-pack.md) and [ROBO-466](ROBO-466-menu-background-as-jpeg-frames.md)
- Date: 2026-12-03
- Affects: `game/src/UiKit.h`, `CControl::renderLook`, `CMainTab::renderShell`, `engine/zeven/src/dkf_ttf.cpp`; base of the ROBO-263 page rewrites and ROBO-262 (HUD)

## Context
- GUI round 7 (rv2-docs `20-product/new UI UX/gui-round-7-handoff.md`) is the approved look: dark panels, Teko titles, Barlow Semi Condensed text, amber accent. Its mock-ups are drawn at 1080p reference pixels.
- The old menu drew each control from per-page textures (`Menu*Back`, arrows) and the condensed bitmap font.

## Decision
- **Kit:** `ui::kit` holds the palette and draws each control state (button kinds, tab, field, check, chip, list row, slider, scroll) in grid units. A mock-up number ports as `R * n`, `R = 600/1080`.
- **Controls:** `CControl::renderLook` maps each style to the kit; geometry, hit tests and listeners stay the control's own. `look` picks primary, destructive or tab; `icon` replaces the arrow textures.
- **Fonts:** interface TTFs bake at their natural width (`dkfCreateFontNatural`); `dkfGetFontMetrics` gives ascent and em, so text sizes match CSS font sizes. The bitmap `fonts/babo` stays for the console and player names, and is the fallback when the pack lacks a font.
- **Shell:** the title band, tabs and footer are drawn by `CMainTab::renderShell`; outside a game a fixed background image, in a game the live map under a panel. Pages snap below `pageAnchor` at `ui::kit::PAGE_H` high.
- **Removed:** News and Credits tabs (ROBO-208), the drop-in bounce and animated backdrop (ROBO-048), the old menu textures (owner, 2026-12-03).

## Consequences
- Pages not yet rewritten show their old layout in the new style; each rewrite replaces one page's controls with the mock-up's.

# ROBO-366: Remove the "Widescreen (Bars)" 4:3 mode

- Status: Accepted
- Date: 2026-12-22
- Affects: `game/src/ViewGeometry.h`, `game/src/UiGrid.h`, `r_widescreen` (`game/src/GameVar.cpp`); amends [ADR 0039](0039-widescreen-stretch-shows-more-map.md) and [ADR ROBO-305](ROBO-305-ui-grid-follows-the-aspect.md); replaces issue #114

## Context
- `r_widescreen 2` drew the game 4:3 between black bars. ADR ROBO-305 took it out of the Options list, so only the console or a config file could set it.
- Six places in the menus, HUD, console, editor and name tags still carried their own copy of its 4:3 arithmetic (issue #114; at a001f9f `game/src/CMenuManager.cpp:130` and `:179`, `ClientRender.cpp:132`, `Console.cpp:216`, `Editor.cpp:395`, `Player.cpp:549`).
- Since ROBO-305 the crosshair was drawn at the real mouse position while aim used the position scaled into the 4:3 view (a001f9f `game/src/GameRender.cpp:289`), so they disagreed in Bars.

## Decision
The view always fills the window. `r_widescreen` accepts 0 and 1, which only pick the 4:3 or wide sizes of the resolution list; a saved 2 is out of range and loads as the default 0. Owner decision, 2026-12-22.

## Consequences
- `view::Rect` is a size without an offset, and no code maps the cursor between window and view.
- No equal-vision 4:3 option on a wide window is left; a 4:3 resolution still gives the 4:3 view.
- A saved 2 used to list the wide sizes and now lists the 4:3 ones. The saved size still loads; `r_widescreen 1` brings the wide list back.
- Rejected: move the six places to `view::current()` (issue #114 as written). It keeps a mode no menu offers, and its aim bug.
- Rejected: close #114 and leave the code. The broken mode stays reachable.

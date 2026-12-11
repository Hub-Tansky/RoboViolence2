# ROBO-262: The HUD is outlined kit text without frames

- Status: Accepted
- Date: 2026-12-03
- Affects: `game/src/ClientHud.cpp`, `Game::renderMiniMap`, `r_chatTextSize`, `r_eventTextSize`, `cl_matchMenuHint`, `game/src/HudText.h` (`ui::consoleLine`), `Console::render`

## Context
- GUI round 7 S13/S14 (`match-and-editor.js` `hudScreen`) puts the HUD in the screen corners as text with a dark edge, no boxes; owner decisions 2026-12-03 in the scope item.

## Decision
- **Drawing:** the HUD draws through `ui::kit` on the whole grid (`ANCHOR_LEFT`), mock-up pixels times `R`. Text uses the kit's outline, drawn from the text without colour codes, since a code sets the colour of the outline passes too (ROBO-310). Chat lines drop their leading `{`/`}` team mark, event lines every brace. The console (~) follows the same rule, except that on its events tab only kill lines lose braces, other console output keeps them (`ui::consoleLine`, ROBO-327).
- **Health:** ink above 50%, amber at or below, the bar blinking at 2 Hz below 25%; the number always shows. It replaces the green-to-red bar.
- **Text sizes:** `r_chatTextSize` and `r_eventTextSize` are 1080p pixels (Options steps 18, 23, 28), no longer 600-line units.
- **Hint:** "Match menu" with the bound key shows until the first match ends (`cl_matchMenuHint`, saved, cleared when a connected client closes).
- **Respawn line:** under the match menu's title while it is open, else at the top centre.

## Consequences
- Chat and events no longer fade out; they disappear when their time ends.
- The reload and heat bars moved from the screen centre to the bottom-right block.

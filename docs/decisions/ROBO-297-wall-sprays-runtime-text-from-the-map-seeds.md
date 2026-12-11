# ROBO-297: Wall sprays are runtime text over paint masks, placed from the map seeds

- Status: Accepted
- Date: 2026-12-11
- Affects: `game/src/MapSprays.h`, `game/src/MapRender.cpp`, `game/src/MapOverrides.h` (`OV_SPRAY`), `game/src/EditorTools.cpp`, `content/sprays/lines.txt`, cvar `r_mapSprays`; implements [ROBO-289](ROBO-289-automatic-map-decoration-and-faked-lighting.md) (sprays); rv2-docs ROBO-297, map art round C

## Context
- ROBO-289 asks for rare anarchy lines on walls, in Rubik Iso (OFL), in neutral tints, with lines the owner can add without art.
- An image model cannot spell reliably, and baked words could not be translated or added later. The owner's round C v2 handoff gives 17 sentences, 9 marks and a paint sheet (overspray, drips, speckle).

## Decision
- **Words are runtime text** in the pack's spray font (`fonts/spray`, Rubik Iso), baked by `dkfCreateFontNatural` like the GUI fonts. Lines come from `main/sprays/lines.txt`; ` / ` breaks a line into rows. Rubik Iso's hatch is thin at play size (owner retest), so letters are drawn five times a hair apart (fake bold).
- **Art from the pack:** `textures/effects/spray_paint` (4 x 2: overspray bands behind the text, drips under it), `spray_wear` (tiling, multiplied in on a second texture unit with eye-linear texgen so wear does not follow the letters), `spray_marks` (4 x 4, 9 marks). Base pack rows are `missing`: without paint or wear the letters draw plain, without the marks atlas no marks, without the font marks only.
- **Placement from the map seeds** (salts 60-69): straight runs of wall faces of one height and one height in front. At most one spray per 40 faces. Lines first, in an order drawn from the whole map so none repeats, on runs in hash order where one fits (as written, else broken at its middle space, at most 0.8 of the face high); then marks fill the budget, at most half as many as the lines. Every spray keeps 4 cells from the others: back-to-back sprays looked placed by a machine (owner review of the 10 maps).
- **Tints per look:** off-white and dull mustard everywhere, black on Wasteland only (it vanished on darker and shaded faces). All under the map art chroma limit.
- **Upright on the wall:** letters stand with their feet toward the floor on every face, like the drips. The camera has perspective, so faces above and below the screen centre show from opposite sides; lettering turned to read upright on screen looked upside down on the wall (owner playtest).
- **Font bound back:** the spray font is bound only while it measures or draws, then the font bound before is put back (`dkfGetBoundFont`): later text such as player names draws with whatever font is bound.
- **Hand placement:** an `OV_SPRAY` override per wall cell (`.bvm` 20203 decoration section, ROBO-298) takes every face run through the cell away from the auto sprays; `OV_NONE` leaves them bare, a line index or a mark (`SPRAY_MARK_VALUE + n`) is sprayed on the cell's first face. Overrides go first, the auto sprays keep their gap from them and skip the lines they show; two overrides may show the same line (the map maker's choice). Editor: Ctrl + left on a wall cycles auto, none, each line, each mark.
- `r_mapSprays` (default on) hides them without a rebuild.

## Consequences
- Editing the line list reshuffles every map's lines; a hand-placed line keeps its index, so inserting lines before it changes it. Append new lines at the end.
- Rejected: words in the image (spelling, no new lines without art).

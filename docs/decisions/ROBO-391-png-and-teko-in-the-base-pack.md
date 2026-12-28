# ROBO-391: The base pack uses PNG textures and the Teko font; drop the TGA and bitmap font loaders

- Status: Accepted
- Date: 2026-12-28
- Affects: ROBO-391, `content/base-pack.tsv`, `content/fonts/`, `tools/gen-placeholder-content.py`, `tools/check-pack.py`, `engine/zeven/src/{CFont,dkt,dkt_image}.cpp`; amends [0065](0065-asset-pack-manifest.md), [0067](0067-font-bytes-and-ttf-baking.md), [ROBO-263](ROBO-263-noir-ui-kit.md), [ROBO-264](ROBO-264-art-pack-checks-and-fixture.md), [ROBO-275](ROBO-275-free-splash-in-content-textures.md) and [ROBO-278](ROBO-278-drop-bv2-asset-compatibility.md) decision 1

## Context
- Only the generated placeholders still used TGA and the 512 x 512 bitmap font. The art pack has PNG and TTF only.
- Before the art pack is installed every text is drawn in the base pack's `fonts/babo`, so its font is visible to players.

## Decision
- Placeholder textures are generated as PNG. `fonts/babo` in the base pack is Teko Medium (OFL-1.1), the file the art pack ships under the same id, tracked in `content/fonts/` with its licence. Ids are unchanged.
- PNG is the only texture format and TTF the only font format: the TGA reader, the bitmap font and the unused `.fnt` reader are removed, with the `minimap.tga` lookups for 3D maps the game never had. `tools/check-pack.py --base` refuses a TGA.
- Asset file names keep matching their ids (`textures/BaboHalo.png`), which are fixed; only the font file takes its real name.
- The generator writes only rows whose source is `generated placeholder`.

## Consequences
- Text looks the same before and after the art pack arrives, except for titles and body text, which then switch to the art pack's other weights and Barlow.
- The generated textures change colour, because the file name with its extension seeds it.
- Packages grow by 174 KB. A third-party pack with TGA textures no longer works.
- Rejected: a generated TTF (a font writer to maintain, for a worse-looking font); DejaVu Sans (another look for the first screens).

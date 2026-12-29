Game data goes in main/. Tracked here: languages/, LaunchScript/, bots/, maps/, textures/, fonts/, base-pack.tsv, weapons.tsv and projectiles.tsv.
base-pack.tsv is the base pack manifest (ADR 0065): one row per asset the game loads, with its id, file, author and licence.
weapons.tsv and projectiles.tsv hold the weapon, projectile and pickup numbers (ADR ROBO-374); they are compiled in, not copied to main/.
maps/ holds the game's own maps (made by the owner, GPL-3.0 like the code); the build copies them into main/maps.
textures/ holds the base pack's real images (GPL-3.0, the first-run splash); the build copies them into main/textures.
fonts/ holds the base pack's font, Teko (OFL-1.1, OFL.txt); the build copies it into main/fonts.
The original assets are not part of this repository; see README.md.

# ROBO-466: Play the menu background as a file of JPEG frames decoded with stb_image

- Status: Accepted
- Date: 2026-12-30
- Affects: ROBO-466, `content/videos/`, `content/base-pack.tsv` (`videos/menu-background`), `game/src/CMainTab.{h,cpp}`, `engine/zeven/src/dkt_image.cpp`; amends [ROBO-263](ROBO-263-noir-ui-kit.md) (Shell: the fixed background image) and [0065](0065-asset-pack-manifest.md) (`type` may be `video`)

## Context
- The owner wants a looping video by The Tella Team ([CC0 1.0](https://www.tella.com/animated-background)) behind the main menu, also under the title band and the footer. The source is a 4K H.264 MP4.
- The client has no video decoder. It already links stb_image, which also reads JPEG.

## Decision
- The video ships as Motion JPEG: 1920 x 1080 JPEG frames one after another, 25 a second, made with `ffmpeg -i <mp4> -an -vf scale=1920:1080:flags=lanczos -c:v mjpeg -q:v 4 -f mjpeg menu-background.mjpeg`.
- It is a base pack asset of the new type `video`, so it plays before the art pack arrives. `CMainTab` picks the frame by the clock, decodes it on another thread and draws the last finished one. A slow machine skips frames.
- Outside a game nothing is drawn behind the title band and the footer. In a game the menu keeps the live map and its bands.
- `--autotest` runs show the first frame only, so screenshots repeat.

## Consequences
- Packages grow by about 5 MB. No new dependency. Each frame is read from the file when it is due.
- The art pack's `textures/ui/menu-background` is no longer drawn.
- Rejected: an H.264, VP9 or Theora decoder (a new dependency on three platforms for one loop); the frames as textures in memory (about 2.5 GB at this size).

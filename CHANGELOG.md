# Changelog

## Unreleased

- Load saves of mods built with LeGo. Their scripts read the slot from the load menu, looked for a quicksave instead and stopped the hidden game on an error message.
- Wait up to 60 seconds for the world after loading instead of 3000 frames. Gothic II needs 2.5 seconds, so a computer that renders more than 1200 frames per second always failed with "World entry timed out".
- Fix black screenshots and videos of renderers that do not use Direct3D 11, for example DirectDraw or Vulkan. The bridge asked the engine for ARGB instead of the BGRA pixels that the protocol promises.

## [0.1.1-build.6](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.1-build.6) — 2026-12-23

- Support `startvideo STEM FPS audio` for stereo AAC from the game process tree. Windowed recordings with audio use real-time pacing at 60 or 40 fps.
- Use `game.startVideo('Walk', { audio: true })` with `@sefaris/gothic-e2e-tests` 0.1.5 or later.

## [0.1.1-build.5](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.1-build.5) — 2026-12-23

- Add `startvideo` and `stopvideo` to protocol 1 for silent, full-frame H.264 recording at 60 or 40 fps in both games. The runner exposes these commands in `@sefaris/gothic-e2e-tests` 0.1.4 and later.

## [0.1.1-build.4](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.1-build.4) — 2026-12-22

- Add `take`, `loot`, `useitem`, `usemob` and `simulatehit` to protocol 1. These commands are available in `@sefaris/gothic-e2e-tests` 0.1.3 and later.
- Read `[SETTINGS]` → `World` for Gothic II new games, matching the game's case-sensitive menu lookup. A profile containing only lowercase `world` now fails before loading. Gothic I and saved games keep their existing behavior.

## [0.1.1-build.3](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.1-build.3) — 2026-12-21

- Document installation, updates and version checks through the runner CLI and Studio.
- Publish a tested DLL when a matching version tag accompanies the push to `master`. Untagged builds still produce drafts.
- The DLL keeps the same engine behavior and protocol 1 as 0.1.0. For silent headless runs, update `@sefaris/gothic-e2e-tests` to 0.1.2 or later. That fix is in the desktop helper and also works with the previous DLL.

## 0.1.0-build.2 — 2026-12-20

- Distribute GothicTest.dll directly as a GitHub Release asset. The file includes version information and third-party notices.
- Add a pinned SDK setup, portable protocol tests, Windows CI and a draft GitHub release for each successful push to `master`.
- Inspect the active trade window and use the engine's merchant operations for Gothic II gold purchases, sales and Gothic I barter.
- Select the Gothic I Classic or Gothic II Night of the Raven adapter at startup.
- Add the `newgame` command to protocol 1. Existing save and inspection commands remain available.
- Decode game text using the language selected by the runner. Skip video playback and mute the game in headless mode.

## 0.1.0

- Initial bridge for Gothic II with named pipe control, state inspection and screenshot capture.

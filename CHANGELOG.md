# Changelog

## Unreleased

- Support `startvideo STEM FPS audio` for stereo AAC from the game process tree. Windowed recordings with audio use real-time pacing at 60 or 40 fps.

- Add optional `startvideo` and `stopvideo` commands to protocol 1 for full-frame H.264 recording at 60 or 40 fps in both games. Existing clients can continue using screenshots alone.

- Read `[SETTINGS]` → `World` for Gothic II new games, matching the game's case-sensitive menu lookup. A profile containing only lowercase `world` now fails before loading. Gothic I and saved games keep their existing behavior.

## 0.1.1 — 2026-12-21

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

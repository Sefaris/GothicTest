# Changelog

## Unreleased

- Distribute GothicTest.dll directly as a GitHub Release asset. The file includes version information and third-party notices.
- Add a pinned SDK setup, portable protocol tests, Windows CI and a draft GitHub release for each successful push to `master`.
- Inspect the active trade window and use the engine's merchant operations for Gothic II gold purchases, sales and Gothic I barter.
- Select the Gothic I Classic or Gothic II Night of the Raven adapter at startup.
- Add the `newgame` command to protocol 1. Existing save and inspection commands remain available.
- Decode game text using the language selected by the runner. Skip video playback and mute the game in headless mode.

## 0.1.0

- Initial bridge for Gothic II with named pipe control, state inspection and screenshot capture.

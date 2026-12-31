# GothicTest

A Union plugin for driving Gothic from automated end-to-end tests. **One Windows x86 DLL supports both games.** It runs commands on the game thread, reads characters and quests, controls dialogue and trading, and captures frames for the test report.

[Installation](#install-the-bridge) · [Compatibility](#compatibility) · [Protocol](docs/protocol.md) · [Build and release](docs/development.md) · [Changelog](CHANGELOG.md)

## Install the bridge

Use a dedicated test installation with Union. Complete any first-run dialogs in a normal window and close the game before installing or updating the DLL.

With [Gothic E2E Tests](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests) 0.1.1 or later, install the bridge from **Settings** in Studio or run the following commands in your test project. Replace the example path with the folder containing `System` and `Data`.

```powershell
npx gothic-test install-bridge --game "D:\Games\Gothic-Test"
npx gothic-test install-bridge --game "D:\Games\Gothic-Test" --check
```

The installer verifies the latest public DLL and backs up a different installed version in `System/GothicTest-backups/`. Use `--check` to compare files without installing anything. Omit `--game` to use the project's configured installation.

For manual installation, [download GothicTest.dll](https://github.com/Sefaris/GothicTest/releases/latest/download/GothicTest.dll) or choose a [specific release](https://github.com/Sefaris/GothicTest/releases). Move any previous bridge DLL outside `System/Autorun`, then copy the new DLL there. Keep only one version per game installation.

```text
Gothic/
├── Data/
└── System/
    ├── Autorun/
    │   └── GothicTest.dll
    └── GothicGame.ini
```

The runner, Studio and desktop helper belong to the separate `@sefaris/gothic-e2e-tests` npm package. Leave its executables in the test project. The only bridge file you need to download is the DLL.

## Compatibility

Use **GothicTest 0.1.24** with [runner 0.1.26](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.26) for [virtual mouse gestures](docs/protocol.md#virtual-mouse-for-foreground-tests). Use a focused, visible game window in a classic test. Check both the read counts and the resulting UI.

Use **GothicTest 0.1.23** with [runner 0.1.25](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.25) for [manual speech skipping](docs/protocol.md#changing-worlds-and-skipping-dialogue) and reloading during a conversation. Version 0.1.23 also waits for pending scripts when a conversation has just started. Replace the DLL while the game is closed.

Use **GothicTest 0.1.21** with [runner 0.1.24](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.24) for [local geometry](docs/protocol.md#local-geometry-and-measured-turns), pickup checks, weapon state, navigation cards and optional physical mouse control. Restart Live after updating the bridge. The experimental movement controller requires `--fair-motor`.

Use **GothicTest 0.1.20** with [runner 0.1.23](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.23) for [Live dialogue receipts](docs/protocol.md#live-discovery-dialogue-and-player-input). Check `dialogReceipts` after restarting Live. Request a fresh context after every load or world change.

Use **GothicTest 0.1.19** with [runner 0.1.21](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.21) for [Live discovery and event history](docs/protocol.md#live-discovery-dialogue-and-player-input). Check `localWaypoints`, `dialogHistory`, `combatCursor`, `liveJournal`, `liveInventoryCursor` and `playerActions` after restarting Live. The runner keeps discovered maps and defaults to fair play. Choose `--assisted` for technical diagnostics. Existing test commands and protocol 1 remain available.

GothicTest 0.1.18 and runner 0.1.20 distinguish [individual strikes in Live](docs/protocol.md#live-combat-and-command-cards). Check `attackIds: true`, compare `frame` with `hitFrame` and use `attackId` to match a combat event to a swing.

Use GothicTest 0.1.17 or later with runner 0.1.19 for `--show-commands` to keep the hero and focused NPC health bars visible. Restart the game after replacing the DLL.

GothicTest 0.1.16 and runner 0.1.19 add [command cards and combat events](docs/protocol.md#live-combat-and-command-cards) and [passage scans](docs/protocol.md#live-passage-scans). Check `commandCards`, `combatEvents` and `passages` in the session details. Start Live with `--show-commands` to display actions in the game.

GothicTest 0.1.15 and runner 0.1.18 add [Live maneuvers](docs/protocol.md#live-maneuvers). Check `maneuvers: true` before running local action sequences, verifying ranged shots, following NPCs, checking room ownership or saving a checkpoint in an empty slot.

GothicTest 0.1.13 and runner 0.1.16 add [live control](docs/protocol.md#live-control) for sessions started with `gothic-test live` or the Studio Live panel. A headless game accepts commands on its own desktop. Use one game installation per client.

GothicTest 0.1.14 and runner 0.1.17 add bound gameplay actions such as `draw`, `attack left`, `block 500` and `sheath`. Wait for the hero to finish drawing a weapon before attacking. The bridge keeps the startup view alive through the title menu so mods can insert views during rendering.

The same pair supports [Live world observations](docs/protocol.md#live-world-observations). Use the runner's `observe`, `actions`, `route to` and `navigate` commands to drive an agent without screenshots. `dialog skip` advances one utterance and `dialog skip all` stops at the next decision. The runner owns action cancellation and subscriptions. This DLL requires no model or network service.

| Game edition | Tested engine version | Executable |
| --- | --- | --- |
| Gothic I Classic | 1.08k_mod | `GothicMod.exe` |
| Gothic II Night of the Raven | 2.6 (fix) | `Gothic2.exe` |

Both editions require Union and use the same x86 DLL. The bridge detects the engine at startup and communicates with the runner over [protocol 1](docs/protocol.md).

GothicTest 0.1.12 and runner 0.1.15 add keyboard and mouse events in menus, headless audio, M4A recording, custom journal actions, indexed global integers, incoming hits, ranged equipment, editor text and a 3D title camera. See the [protocol reference](docs/protocol.md) for command formats and limits.

GothicTest 0.1.11 and runner 0.1.14 support the full DirectInput keyboard, console typing, [new games from the title menu](docs/protocol.md#title-menu), appearance and combat readings, custom font mappings and [camera, HUD and world frame controls](docs/protocol.md#world-frames-and-camera).

GothicTest 0.1.10 and runner 0.1.13 support [loading screen capture](docs/protocol.md#loading-screen-capture). Use `game.newGame({ loadingScreenshots: true })` or `game.load(slot, { loadingScreenshots: true })`. Add `recordLoading: true` to include progress redraws in an active recording.

The same versions support the [character screen and F2 console](docs/protocol.md#character-screen). Send each key separately. Read `game_testmode` after closing the character screen and `consoleOpen` after F2.

GothicTest 0.1.9 and runner 0.1.12 add [mouse wheel input during gameplay](docs/protocol.md#commands). Use `game.mouse.move(dx, dy)` to point at a custom panel, then `game.mouse.wheel('down')` or `game.mouse.wheel('up')` to scroll one notch.

GothicTest 0.1.8 and runner 0.1.11 add [shutdown diagnostics](docs/protocol.md#shutdown-diagnostics) on Windows. Use `--headless --minidump` to capture a local dump if the game encounters an access violation while quitting.

GothicTest 0.1.7 and runner 0.1.10 add [native Esc and wheel navigation](docs/protocol.md#title-menu), persistent key and mouse button holds, relative mouse movement, the X key, inventory selection, character animations, equipment slots and alpha statistics.

With GothicTest 0.1.5 and runner 0.1.9 or later, press several keys on the same frames, for example `await game.keyboard.press(['Ctrl', 'Up'], { frames: 6 })`. The optional [MultiProcess](https://github.com/Patrix9999/MultiProcess) plugin is managed by the runner. Keep it out of Union's `Autorun` folder. This bridge reports its presence at startup.

The optional [MP4 recorder](docs/protocol.md#video-recording) requires a runner with `game.startVideo()` and Windows Media Foundation with the H.264 encoder. Media components load on the first recording request. Capture uses the game's own frame buffer in windowed and headless sessions. Clips are silent by default. On Windows build 20348 or later, `game.startVideo('Walk', { audio: true })` adds stereo AAC from the game's process tree. With GothicTest 0.1.12 and runner 0.1.15 use `--headless --headless-audio --full-dialogs` for hidden game sound. `game.startVideo('Voice', { video: false })` produces M4A with no video track.

GothicTest 0.1.6 adds recording for title and pause menus and the journal. For a four-second title clip, call `await game.menu.open()` in a fresh session, then `await game.startVideo('Menu', { fps: 40 })`, `await game.menu.advance(160)` and `await game.stopVideo()`. This works with runner 0.1.9, including when PNG screenshots are disabled.

## Run a first test

From a project with the runner installed, run `npx gothic-test init` and open `npm run tests:studio`. In **Settings**, choose the game edition, test folder and INI profile. Verify the checks for Union and the bridge. Save the settings.

Use a test save with `game.load()`, or start the profile's initial world without a save. The following example can replace the generated `tests/hero.spec.ts`.

```ts
import { describe, expect, it } from '@sefaris/gothic-e2e-tests';

describe('New game', () => {
  it('enters the world with a living hero', async ({ game }) => {
    const start = await game.newGame();
    await expect(game.locator('hero.hp')).toBeGreaterThan(0);
    await game.advance(20);
    await expect(game.locator('frame')).toBeGreaterThan(start.frame);
    await game.screenshot('World entry');
  });
});
```

Run it with `npm run tests:run -- --headless --screenshots manual`. The bridge waits for a runner session before taking control. Only a visible, loaded game can be handed back to the player. The test runner does not create a save automatically.

With GothicTest 0.1.1-build.8 and runner 0.1.6 or later, use `await game.menu.open()` before loading a world or `await game.menu.pause()` during gameplay to [inspect a menu](docs/protocol.md#title-menu) and take screenshots. In a loaded world, `await game.vob(name).value()` reads a named object's visual and morph animation.

With GothicTest 0.1.4 and runner 0.1.8 or later, `await game.menu.journal()` opens the native journal. Use UP and DOWN to navigate, ENTER to open a list or topic and ESC to return. Inspect `game.menuState?.journal` or take a screenshot at any level. In Options, LEFT and RIGHT adjust the selected choice or slider.

With GothicTest 0.1.25 and [runner 0.1.27](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.27), inspect `await game.saveSlots()` on your dedicated copy. `await game.saveSlot(10)` now requires an empty regular slot, even for an earlier test save. Use `await game.saveSlot(10, { overwrite: true })` only for a slot you own and intend to replace. [Protocol details](docs/protocol.md#regular-saves-and-labels) cover Live checkpoints, in-session restart and gameplay labels. Close the game before replacing the DLL.

## Troubleshooting

For Gothic II, `game.newGame()` requires `World` with a capital W in the profile's `[SETTINGS]` section. Use the same profile as the game's main menu. A lowercase `world` can leave the menu loading the default world while older bridges load the mod. Update the test DLL and restore the original profile if you used that workaround.

| Symptom | Check |
| --- | --- |
| Studio cannot find the plugin | Select the directory containing `System` and `Data`. Verify the DLL filename and the Union installation in that copy. |
| The game opens but the runner times out | Start the copy in a visible window, finish setup dialogs, then confirm the executable and profile. Close other Gothic processes before running again. |
| The runner reports an incompatible protocol or unknown command | Check the DLL version in Windows file properties and update the bridge and runner together. Remove old copies from Autorun. |
| The save slot is empty | Select a populated slot belonging to the active profile, or use `newGame()`. |
| Text is unreadable | Check the runner's game language setting and the language in `SystemPack.ini`. |
| A merchant refused the trade | Compare both inventories and the payment. In Classic, check the values of both trays before accepting. |

## Development

The plugin sources and private headers live in [src/](src/). The [tests/](tests/) directory contains the portable protocol tests. See the [source map](docs/development.md#source-map) for individual modules.

The repository includes two [C++ skills](.agents/skills/README.md) for development and code review. [AGENTS.md](AGENTS.md) explains when to use each guide.

From the repository root on Windows with Visual Studio Build Tools, CMake, Ninja, Git and PowerShell installed, run the following commands.

```powershell
./scripts/fetch-sdk.ps1
./build.cmd
./scripts/check-dll.ps1
```

The result is `artifacts/GothicTest.dll`. See [development and release instructions](docs/development.md) for a local SDK, portable tests, version checks and GitHub Actions. Building the bridge is independent of Node.js and Rust.

## License

The project's original source uses the [MIT license](LICENSE). The bridge embeds the notices for the Union SDK and its linked dependencies in the DLL. See [third-party components](docs/development.md#third-party-components).

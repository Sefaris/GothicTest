# Changelog

## Unreleased

## 0.1.27 - 2027-01-01

Expose explicitly opted-in owned Live virtual-pointer and named fixture contracts. Add scoped per-render Back dispatch through a cooperating panel's normal handler; receipt proves consumption, never closure.

Preserve raw capture evidence while marking the known hidden-system-DirectDraw uniform-world-frame path and uncertain provenance as diagnostic-only. The diagnostic change is tested offline; it does not repair hidden DirectDraw capture.

Isolated SK9 testing verified actual cooperating SOTF menu pointer use, fixture preparation with independent evidence, and details-first Back. Known issue: virtual-pointer motion in the nonpausing SOTF character sheet can also move the in-game camera behind the panel. This release does not claim that issue is resolved or that the freshly rebuilt release binaries themselves were used in the earlier live tests.


Expose an optional per-render public modal report and enabled Live screenshot capture independently of HUD visibility.

Keep tracking loot panel replacements between closed samples until world reset.

Expose Live pause and player HUD indicators under optional `worldView: 1`. Track observed loot pane replacements independently of owner verification.

Add optional Live `lootSource: 1` for verified open pane owners, stamped closure and explicit unknown state on both engines.

Report the DLL product version and add an optional protocol 1 classic `npcframe` read with lifecycle checks. Expose active G2 belts for the hero and classic samples and visible model equipment in Live.

## 0.1.26 - 2026-12-31

Pair with runner 0.1.28. In assisted Live, inspect the hero's own active MOB and native document modal without mutating either. An exact current document revision can be closed by ordinary ENTER, then the active MOB can be released with ordinary BACK. The native save guard refuses known documents and active hero MOBs. Unsupported document runtimes report unknown rather than guessing; MOB release is supported for Gothic II NotR. Verified in an isolated English G2 NotR Bookstand session: native document close, unlock, release, standing movement and empty-slot save. Gothic I was built offline; no Gothic I live acceptance is claimed.

## [0.1.25](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.25) — 2026-12-31

Pair with [runner 0.1.27](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.27).

- Inspect regular save slots and verify writes against fresh game manager metadata and save files. Both classic and Live saves require an empty slot unless replacement is explicit. This also protects earlier test saves.
- Use the native world entry path for Live restarts and check the new generation.
- Set, replace and remove up to eight named gameplay labels independently of command cards.
- Keep classic virtual mouse device hooks out of Live. The same Gothic I test copy that failed during Live startup with 0.1.24 completed both a fresh start and a checkpoint restore after this change.

## [0.1.24](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.24) — 2026-12-30

- Add `virtualmouse` on protocol 1 for [runner 0.1.26](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.26). A foreground classic test can offer signed movement, left clicks and drags to polling clients during gameplay, a native menu or a paused view outside menus.
- Isolate the physical mouse during a gesture, restore its enabled state and report reads for each render. Losing focus or changing the input surface aborts the gesture. Check the UI before issuing further input.
- An independent test control in Gothic I Classic and Gothic II Night of the Raven received all 72 samples. All 54 screenshots confirmed the expected control state. The stock Gothic II pause menu did not poll mouse position in the baseline frame. Individual mod interfaces still need separate checks.

## [0.1.23](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.23) — 2026-12-30

- Allow an early dialogue exit to finish its script before reloading or starting a new game. An actor can still be leaving a routine when the conversation begins. The previous 120-frame limit could reject a safe reload in this case.
- Keep the original frame budget for other panels. A pending exit is never requested twice. The bridge still refuses a reset if the old world changes or the script gets stuck. Compatible with runner 0.1.25.

## [0.1.22](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.22) — 2026-12-30

- Close active trade, dialogue and inventory through the engine before a test reload or new game. Release held input, wait for the old UI to close and report an error if it stays open. This also applies to repeated loads within one test.
- Check that a dialogue partner belongs to the current world before reading its instance for the game state. This guards against an access violation after reloading during a conversation.
- Add `skipline` for explicit speech control in [runner 0.1.25](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.25). Report whether the engine stopped a spoken line. Existing protocol 1 and Live skip commands remain available.

## [0.1.21](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.21) — 2026-12-29

Use [runner 0.1.24](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.24) for the new Live commands. One x86 DLL still supports Gothic I Classic and Gothic II Night of the Raven on protocol 1.

- Probe the floor, drop and clearance in 12 local directions. Check a short corridor or turning arc before moving on an observed route.
- Distinguish loose world items from items in hands, equipment, storage and animation attachments. Recheck availability and focus before pickup.
- Report drawn and equipped weapons together, even when drawing a weapon empties its equipment slot.
- Keep a single navigation card through corrections. A headed Live session can explicitly opt into physical mouse handoff and suspends it on focus loss.

## [0.1.20](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.20) — 2026-12-29

Use [runner 0.1.23](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.23) for [Live dialogue receipts](docs/protocol.md#live-discovery-dialogue-and-player-input). Restart Live after replacing the DLL. Existing protocol 1 commands remain available.

- Live tracks world entries and loads with a session-local generation, including reloads of the same world.
- Read the visible choice menu, inventory trading balance when available, complete journal entries and history cursor in one game-thread sample. Unknown balances remain null.
- Recheck bound choices before Enter and record a receipt ID on the matching history event. A handled input alone cannot establish payment or quest completion.

## [0.1.19](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.19) — 2026-12-28

Use [runner 0.1.21](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.21) for fair Live. Close the game, replace `System/Autorun/GothicTest.dll` and restart Live. Protocol 1 remains compatible with existing test scenarios.

- Added G1 plunder mode and open pane checks for separate corpse inventories. Report the G1 loot transfer gesture.
- Exposed the spell selector's open and movement flags, the injected 3 key state and the observed knockout state of visible fighters.
- Added the Live-only `liveInventoryCursor` capability. Read the active hero pane, selection, G1 category when known and basic item requirements. Hide the selection during trade, looting, interactions and ambiguous contexts.
- Added bounded forward scans, local waypoint and diagnostic graph pages, dialogue history and cursor-based combat outcomes for Live sessions. Discovery and planning stay in the client.
- Added Live spellbook and open loot pane observations. Report hero spell casts from the engine.
- Kept the Live channel responsive during native journal input, including a remapped journal key. Forward original arrow keys to journal handlers in both test and Live menus.

The separate G1 corpse panel and physical 3 + Up selector gesture have offline regression coverage. Both still need confirmation in the game.

## [0.1.18](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.18) — 2026-12-27

Use [runner 0.1.20](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.20) for per-strike conditions and interruptions in Live sequences. Replace `System/Autorun/GothicTest.dll` with the game closed, then restart Live.

- Fixed Live attack phases for multi-strike clips such as `S_1HATTACK`. Scans and inspections now include a distinct `attackId` per strike, a zero-based `comboIndex` and the native `hitFrame` when available. Combat events identify the matching strike when known. The handshake advertises `attackIds: true`.

## [0.1.17](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.17) — 2026-12-27

This fix works with [runner 0.1.19](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.19). Close the game, replace `System/Autorun/GothicTest.dll` and start a fresh Live session.

- Fixed Live command cards detaching the hero and focused NPC health bars on the first action with `--show-commands`. The overlay now uses normal view insertion and leaves native HUD visibility under the game's control.

## [0.1.16](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.16) — 2026-12-27

Use [runner 0.1.19](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.19) or later for command cards, combat events and passage scans.

- Added optional in-game command cards, NPC animation and attack window samples, and a bounded log of damage, stagger and parry evidence in Live.
- The native character screen now reports `characterScreenOpen` and accepts `releasekeys`. Live clients can pause background scans without losing control of the session.
- Added the Live `passages` capability. The bridge samples clearance across the hero's width, checks support and elevation, and reports collisions, door and mover state, occupants and known room ownership.
- Added per-world WayNet node IDs and a read-only A* query that can exclude up to six edges without editing the game's graph.

## [0.1.15](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.15) — 2026-12-27

Use [runner 0.1.18](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.18) or later for Live maneuvers.

- Advertise Live `maneuvers`. Report NPC combat targets, body and AI activity, native focus range, projectiles, loaded ammunition and portal ownership.
- Include the current dialogue window number and distinguish subchoices with different scripts. Materialize packed inventory stacks after loading a save.
- Save Live checkpoints only to empty regular slots. Existing test saves and the quicksave slot are protected.

## [0.1.14](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.14) — 2026-12-26

Use [runner 0.1.17](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.17) or later for the new Live commands.

- Read batches of Daedalus flags, journal topics, dialogue record identifiers, told flags and the last Live answer without invoking script conditions or changing game state.
- Advertise `perception` for Live sessions. Expose bounded line-of-sight scans, entity inspection, obstacle probes, native WayNet routes, inventory and active tasks to runner 0.1.17.
- Expose the speaker, voice activity, current subtitle and stable IDs for the current dialogue options. Suppress stale subtitles as the speaker changes. Live skip stops only the current output unit and voice without advancing the conversation clock.
- Preserve the startup view while rendering the title menu. This fixes a New Balance crash in `zCView::InsertItem` on the first `menu open`, with and without GD3D11.
- Advertise `gameActions` in the protocol 1 greeting. Runner 0.1.17 can use the engine's weapon, attack, parry, turn, jump, sneak and inventory bindings. Classic combat presses both keys together. Gothic II also supports dedicated combat bindings shared with strafing.

## [0.1.13](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.13) — 2026-12-26

Use [runner 0.1.16](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.16) or later for live control.

- Report the game PID, window handle and live control support in the protocol 1 greeting.
- Resolve movement and interaction through the game's key bindings, turn toward a world position and release held inputs.
- Use elapsed time for live sessions while keeping the fixed physics step for regular tests.

## [0.1.12](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.12) — 2026-12-26

Use [runner 0.1.15](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.15) or later for these protocol 1 additions.

- Pass physical keys, mouse buttons and relative movement to active menu controls. Process native click activations and journal navigation events. Scripted walks follow the player's forward binding.
- Allow game audio on a hidden desktop and record AAC-only M4A without copying video frames or starting the H.264 encoder.
- Report selectable journal actions without native topic lists as `custom`. Send Enter to the mod and resume gameplay when its journal action exits.
- Read and update individual global integer array elements with bounds and write protection checks.
- Route incoming hits through the hero's native damage handler and allow ranged weapons through the existing equipment checks.
- Send editor text to the game window and expose code-page characters through `GetChar()`.
- Temporarily override the 3D title camera without changing the gameplay view.

## [0.1.11](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.11) — 2026-12-26

Use [runner 0.1.14](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.14) or later for the new commands and readings.

- Accept physical DirectInput keyboard scan codes alongside existing key names. Append UTF-8 text to the open console and report its edit buffer.
- Send up and down events to the active menu. Support immediate and deferred `NEW_GAME` title actions, including custom selections.
- Expose the hit chance array in Gothic II, model channel fade flags, appearance variants and item slots in menu scenes. Support per-byte font overrides for displayed strings.
- Check world rendering and DXGI presentation, override the gameplay camera for individual renders and optionally suppress the native status display.

## [0.1.10](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.10) — 2026-12-26

Use [runner 0.1.13](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.13) or later for loading screen capture and the character screen and console keys.

- Capture progress bar redraws during new games and save loads. Return selected frames with actual percentages and optionally write each draw to the current MP4. Ordinary loads still skip capture.
- Accept `B`, `C`, `V`, `N`, `F2`, `4` and `ESCAPE`. Step the native character screen while it waits for input. Gothic evaluates the typed code when the screen closes.
- Report the raw `game_testmode` value and `consoleOpen` independently in gameplay snapshots.
- Hide the console before loading a world or ending a session to prevent an access violation during console teardown.

## [0.1.9](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.9) — 2026-12-26

Use [runner 0.1.12](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.12) or later for `game.mouse.wheel()`.

- Add `mousewheel UP` and `mousewheel DOWN` for gameplay and custom panels in both games. Each notch sends one engine event and exposes the same input through `GetMousePos` for one render. The pointer stays in place.

## [0.1.8](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.8) — 2026-12-25

Use [runner 0.1.11](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.11) or later for shutdown diagnostics.

- Record the first access violation during shutdown on Windows. Include the x86 instruction address, module, access target and possible return addresses.
- Let the headless desktop helper capture an optional minidump when the runner passes `--minidump`.

## [0.1.7](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.7) — 2026-12-25

Use [runner 0.1.10](https://www.npmjs.com/package/@sefaris/gothic-e2e-tests/v/0.1.10) or later for the new protocol 1 commands and fields.

- Add `menu escape` to let the game manager choose the mode for Esc during gameplay, including after death. Report `inGame` on open menu snapshots.
- Forward `menu WHEELUP` and `menu WHEELDOWN` to the active menu or journal control as single native mouse wheel events.
- Support persistent key and mouse button holds, relative mouse motion and the physical X key in both games.
- Report model animation channels, native item slots including custom mounts, character facing and combat stats. Include camera direction and the hero's hands, weapon mode and ranged weapon.
- Read and change the open inventory selection by item instance. Classic can switch directly between categories in either direction.
- Initialize DXGI capture separately from Union's shared game hook registry to avoid a startup disconnect with screenshots enabled in Classic.
- Include `numAlphaPolys` and `alphaLimitReached` in gameplay snapshots, even when screenshots are disabled. The count comes from ZenGin in both games. Only Gothic II exposes the limit flag.

## [0.1.6](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.6) — 2026-12-24

- Record title menus, pause menus and the journal in MP4 clips, even with screenshots disabled. After `menu open`, recording `menu advance 160` at 40 fps produces 160 frames in four seconds. This works with runner 0.1.9 and keeps the paused world's clock unchanged.

## [0.1.5](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.5) — 2026-12-24

- Hold several keys and their mapped actions on the same frames, e.g. `key CTRL+UP 6`. Runner 0.1.9 exposes combinations through `game.press()` and `game.keyboard.press()`. Single keys still use the same command.
- Report whether the optional MultiProcess ASI plugin is loaded in the protocol 1 greeting.

## [0.1.4](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.4) — 2026-12-24

- Open and navigate the native journal with `menu journal`. Read the selected title and text, take screenshots and return to the same gameplay frame.
- Adjust choices and sliders with `menu LEFT` and `menu RIGHT`. Menu replies include the current option value. Runner 0.1.8 exposes both features through `game.menu`. Existing protocol 1 clients remain compatible.

## [0.1.3](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.3) — 2026-12-24

- Pass `menu ESC` at the title screen to the native menu handler. Tests can now follow a submenu opened by a mod and inspect the resulting selection with `await game.menu.press('ESC')`.
- Reject attempts to close the title screen or run a terminal action. ESC still returns to the parent from a submenu and resumes gameplay at the pause menu root. The existing runner and protocol 1 remain compatible.

## [0.1.2-build.9](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.2-build.9) — 2026-12-24

- Select the requested slot in the load menu before loading a save. Mods that use LeGo can now find their data for that slot instead of looking in the quicksave.
- Allow up to 60 seconds for world entry. The old 3,000-frame limit could expire before Gothic II finished loading at high frame rates.
- Request BGRA pixels from the engine when capturing frames outside Direct3D 11. This fixes black screenshots with DirectDraw and Vulkan under Wine. On a hidden Windows desktop, system DirectDraw can still return a solid color. Use GD3D11 for headless capture on Windows.
- These fixes also apply to [Linux runs through Wine](https://github.com/Sefaris/gothic-e2e-tests/pull/1) with runner 0.1.7. Protocol 1 is unchanged. See [PR #1](https://github.com/Sefaris/GothicTest/pull/1).

## [0.1.1-build.8](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.1-build.8) — 2026-12-24

- Open the native title screen with `menu open` or pause a loaded game with `menu pause`. Navigate submenus, render menu frames and take screenshots. ESC restores the parent selection or resumes gameplay at the pause menu root.
- Read the menu symbol, selected item and localized label. When the menu has a world and an actor, the reply includes the world, actor, armor and position.
- Inspect the first named world object with `vob NAME` without advancing time. Read its visual, visibility flag and first morph channel's animation and frame. A missing object returns `null`.
- Save a checkpoint with `save SLOT` without resetting the frame counter. The bridge accepts empty slots and saves titled `GothicTest slot N` in the matching slot. It rejects saves during dialogue, inventory use or pause and checks that the hero is alive and conscious.
- Check the available slots before loading or saving. Gothic I supports slots 1–15 and Gothic II supports 1–20. Loading restores the saved playtime.
- These commands extend protocol 1. Use `@sefaris/gothic-e2e-tests` 0.1.6 or later for the new APIs.

## [0.1.1-build.7](https://github.com/Sefaris/GothicTest/releases/tag/v0.1.1-build.7) — 2026-12-23

- Document which runner versions match each bridge build through build 6. The DLL behavior and protocol are unchanged from build 6.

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

# GothicTest protocol 1

The bridge runs inside the game. A client starts a fresh process, connects to it through a local Windows named pipe and sends one command at a time. The TypeScript runner implements this protocol.

## Session and transport

1. The client creates `\\.\pipe\GothicTest-<id>` before it starts the game. Use a fresh 32-character lowercase hexadecimal ID as `GOTHIC_TEST_SESSION` in the child environment.
2. On entering the game menu, the matching Union adapter opens the pipe and sends a framed JSON greeting such as `{"protocol":1,"multiProcess":true}`. The optional boolean reports whether `MultiProcess.asi` is loaded. Older bridges send only `protocol`. With no valid session ID, the game follows its normal menu path.
3. Send an ASCII command terminated by LF. The payload before LF can contain at most 128 bytes. Commands are lowercase and positional. Script identifiers are 1–96 characters from `A–Z`, `0–9` and `_`. Integers are decimal.
4. Read two little-endian unsigned 32-bit lengths, then exactly that many JSON bytes and pixel bytes, in that order. Decode JSON as UTF-8. Both header and body can arrive in fragments. Wait for the complete reply before sending another command.
5. The first world command must be `newgame` or `load SLOT`. Use `quit` for normal termination. A visible, loaded game also accepts `play`, which releases the session to the player. Both return `true`.

Errors use `{"error":"message"}`. A malformed or oversized stream can disconnect the session. Do not retry a partially executed scenario blindly. In particular, inventory transfers and world mutations may have already happened.

## Title menu

After a successful world load, use `menu pause` from gameplay to open the native in-game menu. Menu navigation and `shot` remain available. World commands require resuming first. At the root, `menu ESC` resumes the existing session and returns an empty name and null item and label. ESC in a submenu returns to its parent as usual. The simulation frame counter stays unchanged during navigation.

Use `menu journal` from active gameplay outside dialogue and inventory to pause and open the native log. Replies include a `journal` object with `tab` (active, completed, failed or notes), `focus` (tabs, list or content), `count`, zero-based `index`, `title` and full `content`. The last three fields are null on empty tabs. The existing `journal` query reads the game log directly when gameplay is active.

UP and DOWN navigate the focused control. ENTER or RIGHT enters a nonempty list or opens its selected entry. ESC or LEFT returns to the previous level. ESC on the tabs resumes the game. Use `menu advance N` to redraw and `shot` to capture any of these screens.

In the title and pause menus, `menu LEFT` and `menu RIGHT` adjust the selected choice or slider through the native menu handler. The optional `value` field contains the localized choice text or numeric slider position. Unadjustable items reject those keys. These commands extend protocol 1 without changing existing required fields.

Before the first world command, `menu open` renders the native MENU_MAIN. Use `menu UP`, `menu DOWN`, `menu ENTER` (scripted submenu or Back), `menu ESC` or `menu advance N` (1–300 rendered frames). Replies contain the menu symbol `name`, selected symbol `item` and localized `label`. The latter two can be null. Use `shot` to capture a menu frame.

In a submenu, `menu ESC` returns to the parent. Since GothicTest 0.1.3, ESC at the title root invokes the native handler. If a mod queues a submenu, the bridge opens it and returns its selection. If the handler ignores ESC, the current menu stays active. An attempt to close the root or run an unsupported action returns an error and leaves the test session open.

A menu command never executes a terminal action such as loading, quitting or playing an intro. Use `newgame` or `load SLOT` to leave the menu and enter the world. `quit` closes the test without loading a world. Existing clients can still start directly with a world command.

A menu rendered over an active world may include a `scene` object with `world`, `actor`, nullable `armor` and world coordinates `x`, `y`, `z`. The actor is the player or, in a title world without a player, its sole NPC. UP and DOWN also hold their key during the render so tests can detect movement in the background.

Returning from a submenu restores the previous selection in its parent. Menu renders support both screenshots and [MP4 recording](#video-recording). After resuming, `shot` returns the last gameplay frame from before the pause until the next gameplay render.

## Process settings

| Variable | Effect |
| --- | --- |
| `GOTHIC_TEST_SESSION` | Selects the named pipe. Pass it only to the child process. |
| `GOTHIC_TEST_HEADED=1` | Enables visible pacing, message pumping and manual handoff. |
| `GOTHIC_TEST_HEADLESS=1` | Tells the bridge to skip movie playback. The desktop helper in runner 0.1.2 and later launches the game on an isolated desktop with `-zNoSound -zNoMusic` to disable audio at startup. |
| `GOTHIC_TEST_CAPTURE=0` | Disables screenshot capture. |
| `GOTHIC_TEST_VIDEO_DIR` | Absolute directory for completed MP4 clips. The runner creates a fresh directory per run. Only required for video. |
| `GOTHIC_TEST_SPEED` | Visible playback multiplier from 1 to 8. Defaults to 5. |
| `GOTHIC_TEST_LANGUAGE` | Decodes game text with Windows code pages 1250 for pl, 1251 for ru and 1252 for en or de. Other values use the Windows ANSI code page. |

## Commands

World actions return a state snapshot unless another reply is specified. Queries return the value shown below.

| Command | Result or behavior |
| --- | --- |
| `newgame` | Read the initial world from the active profile and start a fresh session. |
| `save SLOT` | Save the loaded game to slot 1–15 (Gothic I) or 1–20 (Gothic II) and return the current state without resetting the frame counter. Requires a living, conscious hero outside dialogue, inventory and pause. Only empty slots and saves titled `GothicTest slot N` for that slot can be written. |
| `load SLOT` | Load an existing save in slot 1–15 (Gothic I) or 1–20 (Gothic II). Both load operations reset the frame counter. |
| `state` | Read the latest state without rendering another frame. |
| `advance N` | Render 1–300 frames. |
| `key KEY[+KEY...] N` | Hold all distinct keys together for 1–300 ticks, then render one release tick. For example, `key CTRL+UP 6` advances seven ticks. All physical keys and their bound actions are active before the first event. Bindings depend on the profile. |
| `goto WP [N]` | Teleport to a waypoint. Settle for 1–300 frames, default 60. |
| `place X Y Z` | Place the hero at integer world coordinates and refresh nearby NPCs. |
| `walk WP R`, `move X Z R` | Walk toward a point on the horizontal plane. Radius 30–1000. Coordinates range from −1000000 to 1000000. |
| `distance WP` | Number. Horizontal distance in world units. |
| `waituntil H M` | Set the in-game time. Earlier times advance to the next day. |
| `vob NAME` | First named world object or `null` if missing. Returns `visual` (engine name or `null`), `showVisual` (bool), `animation` and fractional `frame` for the first morph channel (both `null` without a channel). Offscreen animations may pause. Lookup uses the identifier syntax and never advances time. |
| `npc ID` | Array of matching character snapshots. Check the active flag before using a position. |
| `item ID`, `give ID N` | Read the hero's item count or grant 1–10000 units directly. |
| `equip ID` | Equip an owned melee weapon or armor if the hero meets the requirements. |
| `simulatekill ID` | Simulate a lethal hit on a nearby living monster of this instance. Experience comes from game scripts. |
| `simulatehit ID` | Apply an edge hit to the closest living NPC of this instance within 20 m. Immortal targets are rejected. Check death or unconsciousness separately. |
| `take ID` | Pick up the closest loose item of this instance within 3.5 m. |
| `loot ID` | Transfer one matching item from the closest dead or unconscious NPC carrying it within 6 m. |
| `useitem ID` | Start using an owned item. Advance until its effect is observable. |
| `usemob SCHEME` | Start a nearby interaction after the engine checks its requirements. |
| `global ID`, `setglobal ID VALUE` | Read or force a signed 32-bit script integer. Writes are limited to mutable scalar globals and return the resulting value. |
| `journal [TOPIC]` | Array of journal topics. Pass a string symbol to filter by the localized heading. |
| `talk NPC`, `choose INFO` | Start a conversation or select an active dialogue option. Advance until a choice, merchant window or dialogue end. |
| `offers INFO`, `knows INFO` | Boolean. Check the current choice menu or whether information has been told. |
| `skip` | Advance spoken dialogue for one accelerated interval. |
| `shot` | JSON width and height followed by tightly packed four-byte BGRA pixels. The client encodes the PNG. |
| `startvideo STEM FPS [audio]` | Arm one recording. Returns `true`. FPS is 60 or 40. The optional literal `audio` enables game audio in windowed mode. |
| `stopvideo` | Finalize the MP4 and return JSON with `width`, `height`, `fps` and `frames`. Clips with an audio track also return `"audio":true`. |

### Video recording

These commands extend protocol 1. The greeting, framing and existing commands remain compatible with older clients. Earlier DLLs return an unknown command error on `startvideo`. The bridge adds `.mp4` to a 1–96 character stem starting with a digit and containing only ASCII letters, digits, underscores and hyphens. The client supplies the directory through the environment and the bridge rejects existing files.

You can start recording before loading a world. The bridge records every subsequent gameplay and menu render, including those inside a single command. Breakpoints, state queries, screenshots and world loading add no frames. Render at least once and send `stopvideo` before reusing the process, handing off control or quitting. A second start, a stop without a start and an empty clip return errors.

To record exactly four seconds of the title menu, open it before starting the clip.

```text
menu open
startvideo 1-002-Menu 40
menu advance 160
stopvideo
```

Expect 160 frames at 40 fps, even with PNG capture disabled. In the title menu, pause menu and journal, `menu advance N` always records N frames at the selected rate. Opening or navigating a menu during a recording also contributes the frames it renders. Menu frames leave the gameplay counter and fractional render remainder unchanged. GothicTest 0.1.5 and earlier omit menu frames.

The simulation counter and command durations use 40 logical ticks per second of ordinary gameplay. At 60 fps the adapter runs three shorter engine steps every two ticks, keeping the fractional remainder across commands. At 40 fps it uses the standard step. Dialogue skipping still accelerates speech. The writer timestamps every render independently of wall time, so headless speed and visible playback multipliers do not set the MP4 rate.

For `startvideo 1-001-Walk 60 audio`, the bridge uses [WASAPI process loopback](https://learn.microsoft.com/en-us/samples/microsoft/windows-classic-samples/applicationloopbackaudio-sample/) for the current process tree on Windows build 20348 or later. Unsupported capture and headless requests fail explicitly. There is no system audio fallback. Older video-only bridges reject the extra argument. Omit it for silent clips.

Audio capture starts on the first recorded gameplay or menu render. The game mix paces the clip at normal speed, overriding the window multiplier until stop. Each render consumes 800 stereo PCM frames at 60 fps or 1,200 at 40 fps. Both MP4 tracks use the same timestamps. AAC encoding uses 48 kHz and 192 kb/s. The bridge drops stale mixer output after a long pause or stall. Use full dialogue playback and a resolution that can be encoded in real time.

### Merchant windows

Use `choose` with the merchant's trade option. The `trade` state field changes from null to `gold` or `barter`. The bridge uses the engine's transfer handlers. A command returning successfully means the attempt completed. Check the actual balances and inventories to determine whether the merchant agreed.

| Command | Edition | Effect |
| --- | --- | --- |
| `stock` | Both | Merchant stock with item instance, amount and base value. Classic also returns the two trays and their valuations. |
| `buy ITEM N`, `sell ITEM N` | Gothic II | Immediate gold trade. |
| `request ITEM N`, `offer ITEM N` | Gothic I | Move goods from one available stack into the requested or offered tray. |
| `accepttrade`, `resettrade` | Gothic I | Attempt settlement or return both trays to their owners. |
| `closetrade` | Both | Discard pending proposals and leave the merchant window. |

Use 1–10000 units per transfer. In Classic, the native transfer argument is a bulk-key flag. The bridge sends individual transfers to preserve the requested quantity.

## Example exchange

The lines below omit frame lengths. The arrows indicate sender direction. State replies are abbreviated.

```text
bridge → {"protocol":1}
client → newgame
bridge → {"frame":3,"world":"WORLD",…}
client → advance 20
bridge → {"frame":23,"world":"WORLD",…}
client → quit
bridge → true
```

The snapshot contains world time, the hero, focus, HUD text, dialogue and merchant state, collision flags and capture readiness. Character coordinates use X and Z as the horizontal plane and Y as height. `oneHanded` is a talent rank in Classic and the hit chance in Night of the Raven.

The public TypeScript API provides typed locators for these fields. For raw integrations consult [Protocol.cpp](../src/Protocol.cpp), [Channel.cpp](../src/Channel.cpp), [Inspect.cpp](../src/Inspect.cpp) and [Trade.cpp](../src/Trade.cpp).

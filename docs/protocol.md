# GothicTest protocol 1

The bridge runs inside the game. A client starts a fresh process, connects to it through a local Windows named pipe and sends one command at a time. The TypeScript runner implements this protocol.

## Observation extensions (unreleased)

The protocol stays at 1. The hello now reports `bridgeVersion` from the same CMake project version as the PE product resource, and `appearance: 1`. A version string alone cannot identify a local build. Classic runners set `GOTHIC_TEST_NPC_FRAME=1` in the test child. Only a connected classic test session with working lifecycle hooks advertises `npcFrame: 1`. Both Live policies reject this command. No ordinary game session receives a command endpoint.

Send `npcframe GUARD_A GUARD_B` as one command (one or more distinct uppercase C_NPC instance symbols within 128 bytes). The game thread reads the current world without advancing. Unknown symbols are errors. An absent spawn yields no row and multiple spawns yield multiple rows. Example fragment with illustrative values, omitting the full character payload

```json
{
  "schema": 1, "frame": 125, "world": "WORLD", "stateGeneration": 7,
  "npcs": [{
    "instance": "GUARD_A", "instanceId": 4312, "npcId": 61,
    "runtimeId": "npc:3", "aiState": "ZS_SLEEP", "mobUse": "using",
    "actualMob": {
      "runtimeId": "mob:4", "vobName": "BED_A", "visual": "BEDHIGH",
      "occupied": true, "state": 1, "targetState": 1
    }
  }]
}
```

Each row also has `character` with the same stats, slots, animations and equipment as the hero snapshot. `instanceId` is the parser index and `npcId` is C_NPC.id. The current valid AI state's name can be null. The NPC must point at a current-world MOB that confirms `IsInteractingWith(npc)`. No pointer gives `none`. An inactive actor or unconfirmed pointer gives `unknown`. Both return `actualMob: null`. Occupancy and current/target state are independent engine readings. Visual and VOB names may be null. A reciprocal link alone cannot prove a settled pose.

Scope runtime IDs to the connection, world and native generation. The runner adds a public session ID per transport. Reacquire after every load, including the same save. Classic state also includes `stateGeneration` with the capability. No engine address is serialized.

Hero and classic frame equipment add `belt` for a single active G2 belt. An unavailable, ambiguous or absent belt and G1 return null. Existing weapon mode, hand slots, drawn weapon, G2 hit chances and G1 talent values retain their meanings.

Visible Live NPCs add base `bodyState` and `appearance` with armor mesh and weapon visual names (`melee`, `ranged`, `drawn`). Unknown or unattached assets are null. No equipment script IDs, belt inventory or exact skill levels are added to Live NPC rows. Use the existing animation channels and weapon mode as evidence. `style` stays null without a validated visible variant.

## Regular saves and labels

GothicTest 0.1.25 advertises `saveSlots` and `debugOverlay`. `saveslots` lists one-based regular slots, excluding quicksave. Each row has `slot`, `occupied`, `consistent`, `revision` and any available title, world, date, game clock, play time and compatibility. The revision is an opaque size and modification-time stamp. The bridge checks the save manager and local slot directory. A missing file, an orphaned directory or a different title blocks writing. Do not edit save directories during a session. Reopen the profile to rebuild a stale manager.

`save SLOT` and Live `sense checkpoint SLOT` require an empty slot. Append the single literal `overwrite` to replace the specified regular slot, including a non-test save. This is destructive. Old titles no longer grant implicit permission. The reply includes `savedSlot` after the native write, a fresh manager lookup and a check of the matching header and changed file stamp. A failed verification can follow a partial write. Inspect before retrying. Use a disposable profile with one writer.

Live `newgame` reuses the existing native game manager path. The owner releases input, invalidates interaction state and verifies a new generation and playable frame. It never writes a slot. The command starts the profile's initial world and bypasses custom title selectors. Close a blocking menu before retrying.

`overlay set ID X Y TTL RRGGBB TEXT`, `overlay remove ID` and `overlay clear` acknowledge with true. Up to eight IDs of 1–16 ASCII letters, digits, underscores or hyphens. X and Y range from 0 to 100 percent of available space. Lifetime is 0–600000 milliseconds, with 0 persistent until removed or disconnected. TEXT is at most 64 printable UTF-8 bytes representable in the active code page. Labels render in the gameplay view on the next frame using the current font. They can shift vertically to avoid another label or a command card. Labels that cannot fit are omitted. No screen object is retained across frames.

## Virtual mouse for foreground tests

The optional protocol 1 command is `virtualmouse SURFACE move DX DY`, `virtualmouse SURFACE click` or `virtualmouse SURFACE drag DX DY [DX DY ...]`. SURFACE is `world`, `menu` (current native menu) or `paused` (game-owned pause outside native menus). Motion is signed 16-bit. A left drag has one to six motion pairs and stationary down/up renders. These are poll samples only. No desktop events or logical action dispatch are generated.

Use a headed idle classic session. A focus, surface, world, device or connection change aborts the gesture. A lost surface receives no further renders. The bridge disarms its synthetic provider on unwind. An interrupted drag may still require the UI to observe neutral input after focus returns. The command refuses Live, recording, held input, status, journal, console, inventory, dialogue and camera overrides.

The real device stays disabled during the gesture. Each sample calls `ProcessInputEvents` before exposing the virtual device to render-time getters. The bridge restores the original device flag on the same input object. Returning from the input pump does not prove a raw mouse poll. The reply contains `surface`, `paused`, `physicalBefore`, `restored`, `released`, `state` and ordered `polls`. Each poll carries a session-local id, dx, dy, left, focused, isolated, inputProcessed and counts for observed UpdateDInput returns during refresh (inputUpdates), render-time virtual device queries (deviceReads), positionReads and leftReads. Zero means no observation through this hook. The same offered delta is stable within that render. A missing read during a drag stops the motion path before the stationary release. The receipt cannot identify a particular UI reader.

## Changing worlds and skipping dialogue

Since 0.1.22 the bridge releases held input and asks the running game to close trade, dialogue and inventory before changing worlds via `load`, `newgame` or `loadframes`. The bridge does not select a reply or accept an offer. It checks the old world between frames and waits for the UI to settle. If closing fails, the request fails before the world reset. The old UI may have changed. Read the state before continuing. Existing restrictions on saving and paused menus still apply.

Since 0.1.23 a dialogue waiting for both exit and script completion gets up to 600 extra ticks. It consumes no additional exit requests. Other panels retain their 120-tick budget. The five-second wall clock limit extends once by 15 seconds for a pending script. Both tick budgets remain cumulative across transitions.

`skipline` returns `{skipped,state}`. In an active conversation it advances up to eight frames and stops at most one active output unit, using the same speaker check as Live. A true `skipped` requires a successful stop. A silent interval can advance frames with `skipped:false`. The runner repeats the command until the requested stop or a dialogue boundary. The original `skip` command for automatic playback and `sense skip` for Live retain their original responses.

## Session and transport

1. The client creates `\\.\pipe\GothicTest-<id>` before it starts the game. Use a fresh 32-character lowercase hexadecimal ID as `GOTHIC_TEST_SESSION` in the child environment.
2. On entering the game menu, the matching Union adapter opens the pipe and sends a framed JSON greeting such as `{"protocol":1,"multiProcess":true}`. The optional boolean reports whether `MultiProcess.asi` is loaded. Older bridges send only `protocol`. With no valid session ID, the game follows its normal menu path.
3. Send an ASCII command terminated by LF. The payload before LF can contain at most 128 bytes. Commands are lowercase and positional. Script identifiers are 1–96 characters from `A–Z`, `0–9` and `_`. Integers are decimal.
4. Read two little-endian unsigned 32-bit lengths, then exactly that many JSON bytes and pixel bytes, in that order. Decode JSON as UTF-8. Both header and body can arrive in fragments. Wait for the complete reply before sending another command.
5. The first world command must be `newgame` or `load SLOT`. Use `quit` for normal termination. A visible, loaded game also accepts `play`, which releases the session to the player. Both return `true`.

Errors use `{"error":"message"}`. A malformed or oversized stream can disconnect the session. Do not retry a partially executed scenario blindly. In particular, inventory transfers and world mutations may have already happened.

## Live control

Starting with 0.1.13 the greeting includes `"live":true`, the game process ID in `pid` and the numeric game window handle in `window`. The process ID can differ from the desktop helper PID. Protocol 1 clients that ignore extra fields keep their normal behavior.

Runner 0.1.16 sets `GOTHIC_TEST_LIVE=1` for live launches only. The client targets 40 Hz and issues `advance 1` when idle. The game uses elapsed time between frames, limited to 1–100 ms per step. A windowed session continues pumping messages without applying a second frame delay. Commands and replies remain strictly sequential. The runner multiplexes local clients outside the bridge. Do not connect a second reader to the game pipe.

- Use `ACTION_FORWARD`, `ACTION_BACK`, `ACTION_LEFT`, `ACTION_RIGHT` and `ACTION_USE` in gameplay key commands. They resolve through the engine's forward, backward, strafe and action bindings.
- When the greeting includes `"gameActions":true` (0.1.14+), `key`, `keydown` and `keyup` also accept `ACTION_TURN_LEFT`, `ACTION_TURN_RIGHT`, `ACTION_WEAPON`, `ACTION_JUMP`, `ACTION_SNEAK`, `ACTION_INVENTORY`, `ACTION_ATTACK`, `ACTION_ATTACK_LEFT`, `ACTION_ATTACK_RIGHT` and `ACTION_BLOCK`. Use the same name for press and release. A classic attack holds the action binding plus a direction. A classic block uses the backward direction. Gothic II's alternative controls use the action, side attack and parry bindings directly. Missing bindings produce an error. These commands do not change targets, equipment or damage directly.
- `face X Z` turns the hero toward a horizontal point in the current world without moving or rendering. Both coordinates are integers from −1000000 to 1000000. A coincident point keeps the current heading.
- `releasekeys` clears all held input without rendering. Both commands reply with `true`. A live client releases keys before shutdown.

### Live discovery, dialogue and player input

The `dialogReceipts` capability in GothicTest 0.1.20 requires the Live clock and the native world lifecycle hooks. `stateGeneration` is a session-local monotonic invalidation token. A load can advance it more than once. Compare equality within one session and discard bindings on any change. Never derive it from a world name, pointer, frame number or save slot.

- `sense context` returns the current world, generation, tick, dialogue conversation and history cursor, visible menu, trading balance and complete journal with entries in one engine request. An unavailable balance is null. Gothic I has no matching currency getter in this SDK. Gothic II uses the inventory label and quantity of the engine trading item only when the inventory is already materialized. The read never unpacks items.
- The owner re-reads this context immediately before a bound choice. `sense choose CHOICE GENERATION RECEIPT_UUID` consumes the last sample, compares the full view again on the engine thread and checks the selected row before Enter. Only the owner supplies the UUID. A correlated choice event carries `receiptId`. The response contains that ID, the event sequence, conversation and generation. Interrupted or unconfirmed input requires reassessment. Never retry Enter on a transport error.
- Legacy `sense choose CHOICE` and history pagination remain available. A receipt records an input handled by the view. Inventory, quest, script and payment outcomes require separate evidence.

These additive protocol 1 capabilities apply to Live sessions. The runner enforces fair versus assisted policy. Treat direct DLL access as a trusted test interface. Keep memory of learned graphs, actor sightings, routes, mod resources and high-level decisions in the client.

- `localWaypoints` enables `sense localwp RADIUS FOV` (maximum 1500 and 120°), assisted `sense graph OFFSET LIMIT` and `sense forward KIND RADIUS FOV LIMIT 0`. Local points and edges require physical visibility. The diagnostic graph includes hidden points. List limits for graph pages are 1–100. Reads do not move the hero.
- `dialogHistory` enables `sense history AFTER LIMIT`. Sequence numbers survive resets. Read pages of 1–100 events and resume at `next`. A gap indicates eviction, load or invalid cursor. The game thread captures accepted output units of the two speakers during conversations. A successful `sense choose` records the selected response.
- `liveJournal` enables `key ACTION_JOURNAL 1` through the active GAME_SCREEN_LOG binding. The native MENU_LOG loop services input and captures. The frame carries `journalScreen` with the existing journal menu shape when active. Only send Escape while that menu owns the input. The deterministic `menu journal` test command remains available.
- `liveInventoryCursor` enables the read-only Live command `sense cursor`. It returns `tick`, `open` (hero inventory), `active` (exclusive control of that pane), `pane`, `category` and `selected`. Only `pane: "hero"` can have a selection. The category is a native G1 category number when known, otherwise null. A selected stack has `instance`, display `name`, `amount`, `equipped` and `requirements` (attribute, value, met). An unknown attribute produces null for met. Scripts can impose further conditions. No list unpacking, cursor writes or remote container initialization occurs during this query. The original test commands `inventory` and `inventory INSTANCE` remain independent. Runner-side `combat watch` uses existing perception commands.
- `combatCursor` adds `sense contacts AFTER FAIR`, where FAIR is 1 for observable contacts and 0 for test diagnostics. Cursors are separate. A missing attacker is null. The 256-entry ring retains evidence from the original damage and parry hooks. Read `cursor` and `gap`, including after the hero dies.
- `playerActions` enables `sense spell` and `sense loot` for registered spells and an already open loot pane. Inspect the active book and reverse lookup of each slot. Script-dependent costs are unknown. A cast increments the counter only on a successful hero cast. Use normal key input for draws, casts and transfers.
- In `sense spell`, `selectorOpen` and `selectorMoving` sample the book's `open` and `in_movement` fields. `key3Held` reports the injected physical key held by the bridge. The weapon mode alone cannot establish selector visibility. Older bridges omit these fields. The runner owns cycling, cancellation and verification.
- G1 `sense loot` includes `transfer` with `action-right` for a corpse and `action` for a chest. The former uses `key ACTION_USE+RIGHT 1`. Existing G2 panes keep their action-only input. A separate generic G1 plunder pane must be open alongside the hero inventory in plunder mode, with no competing external pane, dialogue or MOB interaction. The bridge never selects or instantiates items while inspecting a pane.
- With Live `worldView: 1`, the current gameplay snapshot includes `worldView: {paused, showPlayerStatus}` as booleans from the game. A hidden status HUD can outlast a pause. Neither flag identifies a panel, supplies an exit or proves that the world is safe. HUD visibility alone has no effect on gameplay hints or combat observations. Older bridges omit this capability.
- Live `liveShot: true` advertises enabled screenshot capture. A shot can still fail at capture time.
- Live `publicModal: 1` accepts optional reports from cooperating native mods. In the draw call of a visible input-owning panel on the rendering thread, call the already loaded GothicTest.dll export `extern "C" void __cdecl GothicTest_ReportModalV1(unsigned input)` once per render. Pass 1 for input capture or 2 if the panel currently accepts Escape as Back. Report no hidden data. No report is required for ordinary gameplay. Unsupported values and calls outside a tracked Live render are ignored.
- Current snapshots include `publicModal: {tick, stateGeneration, backKey: "esc" | null} | null`. Multiple reports suppress the key. Reports expire at the next render or generation change. Null means no current report and supplies no evidence of closure. Back can collapse a detail view. No key is sent by observation.
- With Live `lootSource: 1`, `sense loot 1` returns the single open external loot pane or a stamped `kind: "closed" | "unknown"` with null source. Multiple external views, dialogue and unclassified panels are unknown. Only closed can support a final-stack receipt. The original `sense loot` still returns null when no panel is readable.
- New stamped replies include an optional `paneRevision` within the current generation. Compare it before and after transfer, including closure. It changes on an observed replacement, reopening or ambiguous external views. The closed sample retains the last revision. Once started, tracking continues through closed frames until world or generation reset. This opaque serial cannot identify the owner, detect reuse of the same view in place or authenticate an unobserved change. A null owner permits only generic item accounting.
- Open views include `tick`, `stateGeneration` and `source`, for example `{"runtimeId":"mob:3","type":"container"}` or `{"runtimeId":"npc:8","type":"npc"}`. The current world chest must reciprocate the hero interaction and own that exact items pane. A corpse must be a dead, current world NPC returned by the exact typed steal container or own the matching embedded inventory. Generic plunder and unproven ownership give null. Focus, proximity and previous interactions provide no ownership evidence. Scope IDs to the Live session and generation.
- Visible fighter samples distinguish current `knockout` from `dead`. Use the existing contact cursor to establish the outcome at the time of a hit. Unobserved actors supply no fresh outcome.
- The native local graph retains engine names for diagnostics. The fair session owner replaces them with stable identifiers before storing or returning the graph. Use the Live owner as the player-facing interface.

### Live world observations

GothicTest 0.1.21 adds per-object item placement. `placement` can be `ground`, `held`, `equipped`, `attached`, `container` or `unknown`. Ground includes independent items on surfaces such as tables. Read `held`, `attached`, `ground`, `available` and the current action list from the same observation. A previous offer expires when the object changes hands. The runner keeps ownership markers out of fair responses.

The protocol 1 greeting advertises `"perception":true` in 0.1.14. Only a loaded Live game accepts `sense` requests. Use runner 0.1.17 or newer. These requests never advance the clock. The runner serializes them with input and frame commands and implements subscriptions, status and cancellation outside the engine.

| Bridge request | Response |
| --- | --- |
| `sense scan KIND RADIUS FOV LIMIT ALL` | Tick, world, hero position, heading, HP, weapon mode, focus, nearby entities, blocked directions and dialogue. KIND is all, npc, item or mob. Ranges are 1–10000 units, 1–360 degrees and 1–100 results. ALL is 0 for visible or 1 to include obscured objects. |
| `sense inspect ID [all]` | Resolve the ID against the live world and check visibility in all directions. The diagnostic suffix allows hidden objects. |
| `sense ray ANGLE RANGE` | Trace horizontally from the hero and probe the floor below the endpoint. ANGLE is -180 to 180, positive right. RANGE is 1–10000. |
| `sense nearwp RADIUS LIMIT`, `sense findwp NAME LIMIT` | Nearby or matching waypoints with position, distance and connections. Radius up to 100000, limit up to 100. |
| `sense route NAME`, `sense approach ID` | Native WayNet route for the hero to the waypoint or the point nearest a visible entity. Returns availability, length and ordered points. |
| `sense ready ID`, `sense interacting ID` | Check interaction eligibility and focus before sending `key ACTION_INTERACT 1`, or check the current interactive object. Classic Gothic I uses action and forward together. |
| `sense dialog`, `sense choose choice:N:I` | Read the current dialogue or select the indexed line of the current choice generation and send Enter to that view. No dialogue returns null. |
| `sense skip` | Return true only if a current output unit was stopped. End that actor's voice and clear the old subtitle. Never navigate a choice, send Esc or advance frames. The original test command `skip` remains separate. |
| `sense inventory`, `sense use INSTANCE`, `sense equip INSTANCE` | Inspect carried items, requirements and equipped flags or request a normal inventory action. True acknowledges the request. Inspect a later frame to verify the result. |
| `sense journal`, `sense journal all`, `sense journal quest:N`, `sense journal SYMBOL` | Active missions, all topics or one topic with status and entries. Opaque IDs are scoped to a loaded world. A string symbol can identify a topic by its exact title. |
| `sense flags NAME,OTHER,ARRAY[2]` | An array of values in request order. Read up to 24 scalar globals or indexed integers within the 128-byte command limit. Unsupported or absent values yield null. Strings are limited to 512 game bytes. |
| `sense story` | Current tick, true guild, dialogue and last answer submitted via the Live choice command since world load. |
| `sense infos npc:N` | Current or visible partner, last recorded choice for that partner if available, active dialogue and up to 256 existing C_INFO records with known status and script names. |

These reads do not call dialogue condition or information functions. Choices expose script names only for unambiguous matches. The owner can combine multiple read requests for a single snapshot without advancing the simulation.

Entity IDs such as `npc:1` or `item:3` are opaque and world-local. The registry is cleared on load and world change. It resolves live objects before use and exposes no engine addresses. A scan uses the BSP, the hero's field of view and a ray to the object's bounds. Visible objects can still be unreachable. Navigation uses the regular movement binding and probes the floor and progress along the route.

### Live maneuvers

GothicTest 0.1.15 and runner 0.1.18 introduce Live maneuvers. A greeting with `maneuvers: true` enables these additions to protocol 1. Sequences, deadlines, observations over time and the rollback comparison live in the runner. No JSON plan is sent to the game.

- `sense scan` reports NPC `targetingHero`, `attacking`, `moving`, `dead`, `routine` and `aiState`. The `enemy` ID is present only for a target visible in this scan. `sense access` and `sense ray` read portal ownership from the current or probed floor. Missing sector data yields null. Script permissions are unknown.
- `sense ranged npc:N` reads weapon mode, control scheme, ammunition instance index and inventory count, the round in hand, aim, focus, native range, shot indicator and a moving projectile owned by the player. A hidden target has null distance and HP. The runner uses bound action and forward inputs.
- `sense dialog` includes the current `snapshot` number when options are present. Choice IDs expire when the mode, partner, labels or subchoice scripts change. Only `sense choose choice:N:I` presses Enter. It never directly calls a script.
- `sense inventory` unpacks the hero's stored inventory before listing stacks. `sense checkpoint N` is an explicit write. It saves through the normal game manager only to a currently empty, nonzero slot, then returns game state. Normal load resets world IDs.

### Live combat and command cards

With `combatEvents: true`, `sense inspect` and `sense scan` expose NPC animation channels, current attack phase, target and range. Phase comes from a matching combat animation's combo frames or a labelled estimate. Scan replies include up to 48 recent combat events from the last 240 ticks. The bridge observes `oCNpc::OnDamage` and `oCAniCtrl_Human::StartParadeEffects` only during Live rendering. HP loss confirms a hit. Unattributed damage to the hero has a null source. A load invalidates old events. Combat Watch may add inferred events locally.

With `attackIds: true`, an observed attack has a session-local positive `attackId`. Compare IDs for the same actor. A new strike in one animation, a restarted clip or a different clip gets a new ID. Idle actors have null IDs. `frame` is fractional and relative to the whole animation. For `phaseSource: "combo"`, `comboIndex` is zero-based and `hitFrame` is the native optimal hit marker. `activeStart` and `activeEnd` are nominal bounds. Without an explicit end the clip length bounds the window. A consumed hit can enter recovery earlier, with contact reported as active on its tick. For `estimated` windows both `comboIndex` and `hitFrame` are null. A marker alone never confirms contact. Events carry `attackId` when the source's native window can be matched, otherwise null. Reacquire actors and attack IDs after loading.

With `commandCards: true`, Live accepts `commandcard LABEL` with 1–100 printable ASCII bytes. The message is display-only, never parsed as input. Four temporary views at most render inside the game. This command also works during the native character screen. `menuOpen` reports a native menu on the active list.

### Live passage scans

Protocol 1 advertises `passages: true` in the handshake. These queries are read-only and use the loaded world. Route points include a one-based `node` index into the current WayNet. Discard IDs after a load or world change.

- `sense passage DX DZ LENGTH FAN ALLOW_PRIVATE` takes direction components in −1000…1000 (both zero for the hero's heading), length 1…1500 and two 0/1 flags. It returns the sampled `radius`, `height`, `step` and ordered `directions`. Angle 0 covers the requested length. With the fan enabled, ±30°, ±60° and ±90° cover 145 units each.
- A direction reports `obstacle: null` for clear samples or a contact with `kind`, `point` (x,y,z), `distance` and `rise`. The bridge tests three lanes at three heights and samples the ground at intervals of at most 32 units. It checks step height, drops, sustained gradients above 45° and known private portal entries. A cliff with no supporting surface reports the first unsupported sample. The scan is an estimate. Engine collision remains active.
- Solid contacts include `state`, `locked`, `occupied` and a world-local ID where available. A closed mover is classified as `closed-gate` without guessing its script or key. Door `canInteract` checks current focus and readiness and can be null for a scripted condition. No condition is evaluated to discover permission. `sense barrier ID` reads the current state of a previously reported mob or gate, or null if unavailable.
- `sense replan START END A:B,C:D` performs A* with up to six excluded node pairs in both directions. It checks native waypoint and edge usability, skips jumps and chasms and returns the same shape as `sense route`. No path yields `available: false` and an empty point list. The runner validates actual clearance along the resulting route as the hero moves.

## Shutdown diagnostics

The `true` reply to `quit` acknowledges the command before engine teardown. Wait separately for process exit. The protocol is unchanged. On Windows the runner may set `GOTHIC_TEST_FAULT` to an unused absolute path in the run folder. Only the terminal quit path arms the observer. It lets Windows continue normal exception dispatch.

The first shutdown access violation writes a 4,764-byte little-endian record. Three DWORDs hold operation (0 read, 1 write, 8 execute), target address and thread ID. Nine locations follow, each containing the instruction address, module base (two DWORDs) and a zero-padded UTF-16 module basename (260 code units). The first location is the fault. The remaining eight are possible return addresses found among the first 128 DWORDs of the x86 stack. A zero address ends the list. Only associate the record with a matching access violation exit code.

When `GOTHIC_TEST_MINIDUMP` names a dump file, the headless Windows helper creates the session events `Local\GothicTest-<id>-dump` and `Local\GothicTest-<id>-done`. The bridge signals the first and waits up to four seconds for the second. The helper writes a process snapshot outside the game. Keep dumps private.

## Title menu

`menu escape` sends `KEY_ESCAPE` to `CGameManager::HandleEvent` in a loaded world. The bridge takes the mode from the resulting `CGameManager::Menu` call and steps the menu through the existing command loop. If the game declines Esc, the command fails. Use `menu pause` to explicitly request in-game mode, and `menu ESC` for back navigation in an already open menu.

Open menu replies include the boolean `inGame` from `zCMenu::inGameMenu`. The current `item` and `label` reflect the engine selection. Use `shot` to check how the profile renders disabled entries. Older bridges and the empty reply on resume omit `inGame`.

After a successful world load, use `menu pause` from gameplay to open the native in-game menu. Menu navigation and `shot` remain available. World commands require resuming first. At the root, `menu ESC` resumes the existing session and returns an empty name and null item and label. ESC in a submenu returns to its parent as usual. The simulation frame counter stays unchanged during navigation.

Use `menu journal` from active gameplay outside dialogue and inventory to pause and open the native log. Replies include a `journal` object with `tab` (active, completed, failed, notes or custom), `focus` (tabs, list or content), `count`, zero-based `index`, `title` and full `content`. The last three fields are null on empty tabs. The existing `journal` query reads the game log directly when gameplay is active.

An item without a native list reports `tab: "custom"`, focus `tabs`, count zero and no topic selection. Read the menu's `item` and `label` to distinguish actions. `menu ENTER` calls the active journal's event handler. If it exits, the reply has an empty name and null item and label, as on ESC. A mod may open a panel on the next gameplay tick.

Before loading, use `menu camera X Y Z TX TY TZ FOV` with the same coordinates as the gameplay camera. The menu must render a 3D world with a connected camera. The override applies during rendering and persists across menu frames. `menu camera reset` restores the usual view. Both return a menu snapshot after one render. Loading a world clears the override.

UP and DOWN navigate the focused control. ENTER or RIGHT enters a nonempty list or opens its selected entry. ESC or LEFT returns to the previous level. ESC on the tabs resumes the game. Use `menu advance N` to redraw and `shot` to capture any of these screens.

`menu WHEELUP` and `menu WHEELDOWN` deliver one `MOUSE_WHEELUP` or `MOUSE_WHEELDOWN` event to the current menu or focused journal control before rendering the reply. The bridge never repeats the event during redraws or substitutes an arrow when the control ignores it. These protocol 1 additions take no count argument.

`menu SC_36` sends the physical J key. Use decimal DirectInput scan codes from 1 through 237. Native menu handlers process navigation and mod shortcuts. The bridge steps blocking list and viewer transitions explicitly. When a handler resumes gameplay the reply can include `"resumed":true` with an empty menu name and null item and label. Existing menu wire names still work. `walk` queries the current `GAME_UP` binding.

`menu MOUSE_LEFT`, `menu MOUSE_MIDDLE` and `menu MOUSE_RIGHT` send the corresponding `MOUSE_BUTTONLEFT`, `MOUSE_BUTTONMID` and `MOUSE_BUTTONRIGHT` events. The active menu can consume the event, request activation or return to its parent. The bridge steps the resulting selection without re-sending a keyboard event. `menu mousemove DX DY` exposes signed 16-bit deltas through `GetMousePos()` for one menu render. Wheel deltas are also available for one render.

In the title and pause menus, `menu LEFT` and `menu RIGHT` adjust the selected choice or slider through the native menu handler. The optional `value` field contains the localized choice text or numeric slider position. Unadjustable items reject those keys. These commands extend protocol 1 without changing existing required fields.

Before the first world command, `menu open` renders the native MENU_MAIN. Use `menu UP`, `menu DOWN`, `menu ENTER` (scripted submenu, Back or new game), `menu ESC` or `menu advance N` (1–300 rendered frames). Replies contain the menu symbol `name`, selected symbol `item` and localized `label`. The latter two can be null. Use `shot` to capture a menu frame.

In a submenu, `menu ESC` returns to the parent. Since GothicTest 0.1.3, ESC at the title root invokes the native handler. If a mod queues a submenu, the bridge opens it and returns its selection. If the handler ignores ESC, the current menu stays active. An attempt to close the root or run an unsupported action returns an error and leaves the test session open.

Only a title screen can start a world with `menu ENTER`. The bridge handles `SEL_ACTION_CLOSE NEW_GAME` and checks for a queued action during rendering. For custom selectors with no declared action, it renders the transition for up to one second. A later `menu advance N` can finish a longer transition. The reply on entry contains an empty `name`, null `item` and `label`, and the world snapshot in `started`. Loading saves, playing movies and quitting via menu commands remain unsupported. Use `newgame` or `load SLOT` to bypass title selections.

A menu rendered over an active world may include a `scene` object with `world`, `actor`, nullable `armor` and `melee`, model `slots` and world coordinates `x`, `y`, `z`. The actor is the player or, in a title world without a player, its sole NPC. UP and DOWN invoke the active menu's event handler and hold their key during the render.

Returning from a submenu restores the previous selection in its parent. Menu renders support both screenshots and [MP4 recording](#video-recording). After resuming, `shot` returns the last gameplay frame from before the pause until the next gameplay render.

## Process settings

The optional `GOTHIC_TEST_TEXT_MAP` variable contains space-separated decimal byte and Unicode scalar pairs such as `154=1056 205=1091`. The bridge applies this mapping before code-page conversion to labels, dialog choices, journal and HUD strings. Script identifiers are unaffected. Set `GOTHIC_TEST_DX11=1` to require DXGI presentation for `worldready` even with PNG capture disabled.

| Variable | Effect |
| --- | --- |
| `GOTHIC_TEST_SESSION` | Selects the named pipe. Pass it only to the child process. |
| `GOTHIC_TEST_HEADED=1` | Enables visible pacing, message pumping and manual handoff. |
| `GOTHIC_TEST_HEADLESS=1` | Tells the bridge to skip movie playback. The desktop helper in runner 0.1.2 and later launches the game on an isolated desktop with `-zNoSound -zNoMusic` by default. |
| `GOTHIC_TEST_HEADLESS_AUDIO=1` | Keep sound and music enabled on the hidden desktop. Set before the helper starts. Movie skipping stays active. |
| `GOTHIC_TEST_CAPTURE=0` | Disables screenshot capture. |
| `GOTHIC_TEST_VIDEO_DIR` | Absolute directory for completed MP4 and M4A clips. The runner creates a fresh directory per run. Only required for recording. |
| `GOTHIC_TEST_SPEED` | Visible playback multiplier from 1 to 8. Defaults to 5. |
| `GOTHIC_TEST_LANGUAGE` | Decodes game text with Windows code pages 1250 for pl, 1251 for ru and 1252 for en or de. Other values use the Windows ANSI code page. |

## Commands

World actions return a state snapshot unless another reply is specified. Queries return the value shown below.

Snapshots include two nullable renderer fields alongside `dxFrame`. The bridge reads them after the last gameplay render and before the blit. It never resets ZenGin statistics. Reading `state` again, taking a screenshot or opening a menu keeps that sample until another gameplay render. A multi-frame command reports its final render only.

- `numAlphaPolys` is the nonnegative `zTRnd_Stats::numAlphaPolys` from `zrenderer->GetStatistics()`, or `null` if unavailable.
- `alphaLimitReached` is the boolean result of `zrenderer->GetAlphaLimitReached()` in Gothic II. Gothic I lacks this method and returns `null`. The bridge also returns `null` when no renderer is available.

These are ZenGin values. A replacement renderer can bypass the engine's alpha pool. A zero count and a false flag describe only the reported frame. Protocol 1 bridges through GothicTest 0.1.6 omit both fields.

| Command | Result or behavior |
| --- | --- |
| `newgame` | Read the initial world from the active profile and start a fresh session. |
| `save SLOT [overwrite]` | Save to slot 1–15 (Gothic I) or 1–20 (Gothic II) without resetting the frame counter. Requires a living, conscious hero outside dialogue, inventory and pause. Empty only by default. |
| `load SLOT` | Load an existing save in slot 1–15 (Gothic I) or 1–20 (Gothic II). Both load operations reset the frame counter. |
| `state` | Read the latest state without rendering another frame. |
| `advance N` | Render 1–300 frames. |
| `key KEY[+KEY...] N` | Hold all distinct keys together for 1–300 ticks, then render one release tick. For example, `key CTRL+UP 6` advances seven ticks. All physical keys and their bound actions are active before the first event. Bindings depend on the profile. |
| `keydown KEY`, `keyup KEY` | Hold or release one key and advance one tick. Holds persist across commands. A second down, a press overlapping a held key or an unmatched up fails. Release before entering a menu. World loads, manual play and teardown clear holds. |
| `mousemove DX DY` | Supply relative motion to ZenGin for one render. Both deltas are signed integers in −32768…32767. The wheel stays at zero. |
| `mousewheel UP\|DOWN` | Send one `MOUSE_WHEELUP` or `MOUSE_WHEELDOWN` event during gameplay and advance one tick. For the first render, `GetMousePos` returns zero X/Y motion and a wheel delta of +1 (up) or −1 (down). |
| `inventory` | Return the selected item instance or `null` for a closed or empty inventory or during dialogue. No tick. |
| `inventory ID` | Highlight an owned instance in the open hero inventory outside dialogue, switching categories in Classic if needed. Render one tick and return state. |
| `goto WP [N]` | Teleport to a waypoint. Settle for 1–300 frames, default 60. |
| `place X Y Z` | Place the hero at integer world coordinates and refresh nearby NPCs. |
| `walk WP R`, `move X Z R` | Walk toward a point on the horizontal plane. Radius 30–1000. Coordinates range from −1000000 to 1000000. |
| `distance WP` | Number. Horizontal distance in world units. |
| `waituntil H M` | Set the in-game time. Earlier times advance to the next day. |
| `vob NAME` | First named world object or `null` if missing. Returns `visual` (engine name or `null`), `showVisual` (bool), `animation` and fractional `frame` for the first morph channel (both `null` without a channel). Offscreen animations may pause. Lookup uses the identifier syntax and never advances time. |
| `npc ID` | Array of matching character snapshots. Check the active flag before using a position. |
| `item ID`, `give ID N` | Read the hero's item count or grant 1–10000 units directly. |
| `equip ID` | Equip an owned melee weapon, ranged weapon or armor through CanUse and EquipItem. |
| `hithero ATTACKER DAMAGE TYPE` | Pass raw damage (1–1000000) to the hero's OnDamage and advance one tick. Use the nearest matching living NPC within 20 m or `-` for no attacker. TYPE is BARRIER, BLUNT, EDGE, FIRE, FLY, MAGIC, POINT or FALL. |
| `simulatekill ID` | Simulate a lethal hit on a nearby living monster of this instance. Experience comes from game scripts. |
| `simulatehit ID` | Apply an edge hit to the closest living NPC of this instance within 20 m. Immortal targets are rejected. Check death or unconsciousness separately. |
| `take ID` | Pick up the closest loose item of this instance within 3.5 m. |
| `loot ID` | Transfer one matching item from the closest dead or unconscious NPC carrying it within 6 m. |
| `useitem ID` | Start using an owned item. Advance until its effect is observable. |
| `usemob SCHEME` | Start a nearby interaction after the engine checks its requirements. |
| `global ID`, `setglobal ID VALUE` | Read or force a signed 32-bit script integer. Writes are limited to mutable scalar globals and return the resulting value. |
| `globalat ID INDEX`, `setglobalat ID INDEX VALUE` | Read or force one signed 32-bit global integer array element and return its value. INDEX starts at zero and must be less than the symbol's element count. Class fields and scalar symbols are rejected. Constants and externals cannot be written. |
| `journal [TOPIC]` | Array of journal topics. Pass a string symbol to filter by the localized heading. |
| `talk NPC`, `choose INFO` | Start a conversation or select an active dialogue option. Advance until a choice, merchant window or dialogue end. |
| `offers INFO`, `knows INFO` | Boolean. Check the current choice menu or whether information has been told. |
| `skip` | Advance spoken dialogue for one accelerated interval. |
| `shot` | JSON width and height followed by tightly packed four-byte BGRA pixels. The client encodes the PNG. |
| `startvideo STEM FPS [audio\|audio-only]` | Arm one recording at 40 or 60 fps. Use `audio` for MP4 with sound or `audio-only` for M4A. Returns `true`. |
| `stopvideo` | Finalize the recording and return JSON with `width`, `height`, `fps` and `frames`. Clips with an audio track also return `"audio":true`. M4A also returns `"video":false` with zero dimensions. `frames` counts audio ticks at the requested rate. |

Use `X` for the physical X key. The three key commands also accept `MOUSE_LEFT`, `MOUSE_MIDDLE` and `MOUSE_RIGHT`. Keys bound to the same action keep the action active until the last release. Motion goes to ZenGin's mouse queries and leaves the desktop pointer alone.

### Loading screen capture

From 0.1.10, `loadframes SLOT TARGETS [video]` uses the normal world entry path with optional capture. Slot 0 starts a new game. Other values select an existing save. Supply one to eight increasing integer percentages separated by commas, such as `0,50,100`. Use `-` for video alone. The optional `video` flag requires an active recording. PNG targets require screenshot capture enabled. Use the same timeout as for `load`.

The response contains the ordinary ready snapshot in `state`, the total progress redraw count in `draws` and an array of actual `percentages` in target order. For example, `loadframes 0 0,50,100` can return `[0,51,98]` in `percentages`. Retrieve each buffered frame once with `loadshot INDEX` (zero-based), using the same response format as `shot`. A new load clears unread images.

The bridge samples the active game's loading bar at `zCViewProgressBar::Draw`. Endpoints 0 and 100 mean first and last draw. Other targets use the nearest percentage with ties going to the first match. Targets can share a draw. If the bar never draws, the capture command returns an error. Video includes one frame per draw at the selected FPS, independent of simulation ticks and elapsed load time.

### Character screen

The keyboard accepts `SC_<decimal>` physical scan codes in the DirectInput keyboard range, including `SC_33` for F and `SC_207` for End. Older key names remain valid. With F2 visible, `type HEX` appends printable UTF-8 bytes encoded as hexadecimal to the console edit buffer, then advances one tick. Split long text on character boundaries within the 128-byte command limit. The current line is limited to 255 game bytes. Read `consoleInput` before sending `key ENTER 1` to submit. A hidden console reports null.

From 0.1.10, `key`, `keydown` and `keyup` accept `B`, `C`, `V`, `N`, `F2`, `4` and `ESCAPE` in addition to the earlier keys. Send one command per letter. With default bindings, use B, M, A, R, V, I, N, B, then F2. Use ESCAPE to dismiss the console and B, 4, 2, B to disable test mode. Use `menu escape` to open the pause menu.

While the native character screen is open, `advance` renders the screen and keeps the world paused. `characterScreenOpen` is true in the opening reply and while the status loop owns input. The first state after closing reports false. Keyboard commands, `releasekeys`, `state`, `npc`, `global`, `item`, screenshots and video remain available. The engine processes the code before the closing key returns its snapshot. A load, new game, handoff or quit first unwinds the native screen. Mods that replace this screen handle the same input through their own callbacks.

With F2 closed, `text HEX` sends printable UTF-8 editor text, one scalar per tick. The bridge sends WM_UNICHAR when supported or WM_CHAR to the game's window. A plugin polling GetChar can consume one byte per tick in the configured game code page. A Unicode window can receive characters outside that page. An ANSI-only field requires representable characters. Split requests at Unicode scalar boundaries. This path does not press physical gameplay keys.

### World frames and camera

- `worldready` returns a boolean. It checks the active world's render and the absence of the native load screen and pause. With GD3D11 it requires presentation and synchronizes a captured GPU buffer when present. Renderer-specific background tasks and custom overlays are outside this check.
- `camera X Y Z TX TY TZ FOV` overrides the gameplay view during rendering. The last three coordinates describe a target with a different X or Z. Horizontal FOV is in degrees from 15 through 110. Use `camera reset` to release it.
- `hud hide` and `hud show` control suppression of the native status display. Camera and HUD commands advance one tick and their effects reset on a world load.
- Hero and NPC snapshots include `head`, `faceTex`, `bodyTex` and `hitChance`. Gothic II returns all five native values including index zero. Gothic I returns an empty array. Each active animation reports a boolean `isFadingOut`.
- The optional `hero.weaponState` uses the native weapon mode and both hands in one sample. `mode` is `sheathed`, `fist`, `melee`, `ranged`, `spell` or `unknown`. `drawn` is the single hand item matching a melee or ranged mode, otherwise null. `equippedMelee` and `equippedRanged` use the native equipment slots, falling back to that confirmed item if the corresponding slot is empty. The existing `melee`, `ranged`, hand fields and numeric `weaponMode` keep their previous semantics.

### Video recording

These commands extend protocol 1. The greeting, framing and existing commands remain compatible with older clients. Earlier DLLs return an unknown command error on `startvideo`. The bridge adds `.mp4` to a 1–96 character stem starting with a digit and containing only ASCII letters, digits, underscores and hyphens. The client supplies the directory through the environment and the bridge rejects existing files.

You can start recording before loading a world. The bridge records every subsequent gameplay and menu render, including those inside a single command. Breakpoints, state queries, screenshots and ordinary loads add no frames. Use `loadframes` with `video` to include progress redraws. Render at least once and send `stopvideo` before reusing the process, handing off control or quitting. A second start, a stop without a start and an empty clip return errors.

To record exactly four seconds of the title menu, open it before starting the clip.

```text
menu open
startvideo 1-002-Menu 40
menu advance 160
stopvideo
```

Expect 160 frames at 40 fps, even with PNG capture disabled. In the title menu, pause menu and journal, `menu advance N` always records N frames at the selected rate. Opening or navigating a menu during a recording also contributes the frames it renders. Menu frames leave the gameplay counter and fractional render remainder unchanged. GothicTest 0.1.5 and earlier omit menu frames.

The simulation counter and command durations use 40 logical ticks per second of ordinary gameplay. At 60 fps the adapter runs three shorter engine steps every two ticks, keeping the fractional remainder across commands. At 40 fps it uses the standard step. Dialogue skipping still accelerates speech. The writer timestamps every render independently of wall time, so headless speed and visible playback multipliers do not set the MP4 rate.

For `startvideo 1-001-Walk 60 audio`, the bridge uses [WASAPI process loopback](https://learn.microsoft.com/en-us/samples/microsoft/windows-classic-samples/applicationloopbackaudio-sample/) for the current process tree on Windows build 20348 or later. Unsupported capture and requests in muted sessions fail explicitly. There is no system audio fallback. Older video-only bridges reject the extra argument. Omit it for silent clips. `startvideo 1-001-Voice 40 audio-only` bypasses video encoding and framebuffer readback for the recording. Explicit screenshots remain independent.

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

The snapshot contains world time, the hero, focus, HUD text, dialogue and merchant state, collision flags and capture readiness. Character coordinates use X and Z as the horizontal plane and Y as height. The following protocol 1 additions may be absent from older bridges.

- `game_testmode` is the integer from `oCGame`. `consoleOpen` reports whether the active ZenGin console is visible. Both fields are absent before 0.1.10.
- Both `hero` and `npc ID` entries include the current `dexterity` from `attribute[NPC_ATR_DEXTERITY]`, independent of script values in `aivar`. The `oneHanded`, `twoHanded`, `bow` and `crossbow` values are talent values in Classic and hit chances in Night of the Raven.
- `direction` is the character's forward vector in world space. Top-level `cameraDirection` is the active camera's forward vector. Each has `x`, `y`, `z` components or is `null` if unavailable.
- `animations` contains active model channels with `name`, `layer`, fractional `frame` and prototype `frameCount`. Multiple channels can overlap. A missing model yields an empty array.
- `slots` maps each native inventory slot name to an item instance or `null` for an empty or non-item slot. This includes mod-defined slots. An absent key means the slot was absent. Visual attachments outside the inventory are not items.
- On the hero, `leftHand` and `rightHand` report the current hand items. `weaponMode` is the numeric result of `GetWeaponMode()`. `ranged` reads the equipped ranged weapon and falls back to a held ranged item in bow or crossbow mode. The existing `melee` field still reads the engine equipment slot, which can be empty during combat.

The public TypeScript API provides typed locators for these fields. For raw integrations consult [Protocol.cpp](../src/Protocol.cpp), [Channel.cpp](../src/Channel.cpp), [Inspect.cpp](../src/Inspect.cpp) and [Trade.cpp](../src/Trade.cpp).

### Local geometry and measured turns

`localGeometry` requires the Live clock and generation hooks. The owner uses these read-only protocol 1 requests only with `--fair-motor`. It checks `world`, `stateGeneration` and `tick` before accepting samples. These operations never face, move or teleport the actor.

- `sense localwp RADIUS FOV HINTS` keeps the forward query and adds a bounded recheck. `HINTS` is `-` or up to three previously observed integer `X,Y,Z` triples separated by semicolons. Within 350 cm, an already learned endpoint outside the cone can reconnect only after current line of sight, footing and local approach checks. It is returned as `visible:false`. The owner rejects any such row not matching a requested, known alias. The optional `anchor` marks a measured nearby starting point. Connections still require an actual WayNet edge between sampled endpoints and a clear line. No jumping or chasm edges are added. The original two-argument query is unchanged.
- `sense geometry CM` returns 12 hero-relative directions from 0 to 330 degrees with floor, end elevation and first obstruction. Range is 1–350 cm. An obstructed direction has no end elevation. All entities and restricted space appear as generic solids.
- `sense corridor DX DZ CM FAN 0` uses three body lanes and checks ground, walls and elevation. The principal direction is capped at 350 cm. The optional legacy side fan probes 145 cm. Obstacle identities, room names and lock details are omitted.
- `sense arc MILLIRADIANS` accepts −500 to 500. Seven three-lane probes sample a 135 cm movement arc through the requested angle and a 0.1 radian margin. The reply returns `clear` without exposing contacts. This samples discrete paths, so actual motion and interrupts must still be checked after each pulse.

### Optional mouse ownership and navigation cards

The launcher explicitly opts in through `GOTHIC_TEST_PHYSICAL_MOUSE=1`. Only a headed Live session with input available advertises `physicalMouse`. A single `sense physicalmouse on|off|status` returns `physicalMouseActive`. Enabling requires the foreground, a connected device, a loaded world and no held synthetic input. Frames check foreground and device status. A lost foreground disables the mouse with no automatic re-enable. `releasekeys`, world loads and teardown release ownership. The original process-local prohibition on cursor grabs and warps stays in force. No calls to `play` or desktop focus APIs are required.

With `navigationCards` the existing `commandcard` accepts reserved labels starting with `@nav ` and `@end `. They start and finish a single numbered navigation card. Other cards retain the original timeout. A completed navigation card expires normally. UI views remain scoped to one render.

### Assisted Live documents and MOB release

GothicTest 0.1.26 advertises `documentModal` and `mobInteraction` with supported Live generation tracking. `sense document` observes the native active document callback, not document text. `open:null` means the runtime could not be recognized; it is not proof of closure. `sense documentclose REVISION GENERATION TICK` accepts only a previously observed, still current top document and no competing modal or held input; dispatches ordinary ENTER. A confirmed closed callback and unlocked movement are necessary before attempting the separate ordinary MOB release. Native saves reject a known open document and an active hero MOB before the save transaction. The exact ENG G2 NotR Bookstand was validated in-game; Gothic I detection and native build were checked offline only.

### Opt-in Live virtual pointer and named mod test fixtures

Protocol 1 advertises `virtualPointer:1` only when `GOTHIC_TEST_LIVE_VIRTUAL_MOUSE=1` is explicitly enabled in an owned assisted Live test session. `virtualmouse world|paused ...` is scoped to the current engine-owned, non-minimized HWND and game generation; no OS focus, physical cursor, or system click is changed. Classic virtual input retains foreground requirements. The receipt includes `scope`, `sessionOwned`, actual foreground samples and getter reads; `readsComplete` only verifies consumption by an input getter, not a resulting in-game action. A cooperating custom UI can query `GothicTest_HasVirtualPointerV1()` only during the specific armed sample in its own game-thread render. It must not bypass unrelated OS focus checks.

`testFixture:1` requires explicit `GOTHIC_TEST_FIXTURES=1`. `testfixture NAME` accepts strictly lowercase letters, digits and hyphens, at most 64 characters. A trusted cooperating mod may pull the exact allowlisted name using `GothicTest_TakeFixtureV1(name)` and acknowledge once via `GothicTest_CompleteFixtureV1(name, accepted)` in the same game-thread render. The bridge verifies generation and frame and returns `accepted`, `rejected`, `unsupported` or `unconfirmed` with `proof:false`. No dynamic symbol/address execution is exposed. Verify any in-game effect independently. Fixture execution is not ordinary gameplay and must not be scored as gameplay progress. Both additions are opt-in test capabilities requiring live acceptance on the target renderer/mod.


### Scoped Back and diagnostic capture provenance

A visible cooperating panel may optionally report `GothicTest_ReportModalBackV1(const void* provider)` instead of its ordinary `GothicTest_ReportModalV1` report when it can accept its normal Back handler without foreground focus. The provider is an opaque identity, never dereferenced or invoked. Reports may select a scoped Back only for the current render, generation, and explicitly opted-in owned Live virtual-pointer session. Competing reports suppress Back. The `publicModal` object additionally advertises `backMethod: "scoped"` when this specific path is available; `backKey` remains `"esc"` or null.

`sense modalback GENERATION TICK` arms the exact current provider for one next game render. The mod must consume `GothicTest_TakeModalBackV1(provider)` once in its normal input/render path and run the existing Back handler. No arbitrary function or callback is called. The reply `modalBack: { consumed: true, proof: false, stateGeneration, fromTick, tick }` confirms this dispatch only. A changed world, stale tick, absent consent or non-consumed request fails. Observe current state independently: Back may collapse details rather than close a panel. Focused/classic input and unknown modalities retain their existing handling.

For capture, optional `captureAssessment: "problematic-ddraw-world"` marks a uniform native front buffer only when the system DirectDraw backend and hidden private desktop world render are proven. `"unknown-ddraw"` marks uncertain capture provenance for this scope. Preserve the raw image for diagnostics; neither assessment is suitable visual evidence, and this does not repair the capture backend. No general flat-frame rejection is applied to other renders.

Known integration limitation: a cooperating SOTF nonpausing character sheet accepted virtual pointer/Back in the isolated SK9 test, but virtual pointer movement also changed the in-game camera pitch behind the panel. This is separate from the verified scoped Back behavior; the bridge does not guarantee every consumer isolates its camera input.

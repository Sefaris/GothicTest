# Developing GothicTest

## Build the DLL

Use a Windows machine with Git, PowerShell, Visual Studio 2022 Build Tools with x86 C++ and Windows SDK support, CMake 3.21 or newer, and Ninja. Start in the directory containing this project's CMakeLists.txt.

```powershell
./scripts/fetch-sdk.ps1
./build.cmd
./scripts/check-dll.ps1
```

The fetch script checks out a [pinned Union template revision](https://github.com/Patrix9999/union-plugin-template/tree/42a8a0cb61a5390696cdbcfe1a918c9e1b25b6f8) under `vendor/template` and initializes the Union dependencies. The build script finds MSVC with vswhere, activates the x86 tools, configures Ninja in Release mode, runs CTest and installs `artifacts/GothicTest.dll`. The checker reads the PE and version headers without loading the DLL.

To reuse an existing SDK, skip the fetch step and set `$env:UNION_SDK` to an initialized `dependencies/union` directory before running `./build.cmd`. Use a fresh build directory when changing SDK revisions.

For manual builds, run the following in a Visual Studio x86 developer shell.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DUNION_SDK="$PWD/vendor/template/dependencies/union"
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure --no-tests=error
cmake --install build --prefix artifacts
```

## Portable checks

The parser, command buffering, encoding selection and timing arithmetic can be tested without Union, Windows or a game installation.

```sh
cmake -S . -B checks -DGOTHICTEST_BUILD_PLUGIN=OFF -DBUILD_TESTING=ON
cmake --build checks
ctest --test-dir checks --output-on-failure --no-tests=error
```

## Source map

The [src](../src) directory contains the plugin implementation and its private headers. [Protocol tests](../tests/ProtocolTests.cpp) include the portable headers from the same directory and compile without the game SDK.

| Files | Responsibility |
| --- | --- |
| [Engine.hpp](../src/Engine.hpp), [Plugin.cpp](../src/Plugin.cpp) | Select the Union hook space, input hooks and menu entry. |
| [Channel.cpp](../src/Channel.cpp), [CommandBuffer.hpp](../src/CommandBuffer.hpp), [Protocol.cpp](../src/Protocol.cpp) | Read the named pipe, frame replies and validate command arguments. |
| [Session.cpp](../src/Session.cpp), [Playback.hpp](../src/Playback.hpp) | Load worlds, advance frames, hand control back to the player and shut down. |
| [Inspect.cpp](../src/Inspect.cpp), [GameEncoding.hpp](../src/GameEncoding.hpp) | Read game state and convert game text to UTF-8. |
| [LiveWorld.cpp](../src/LiveWorld.cpp), [Waypoints.cpp](../src/Waypoints.cpp) | Resolve world-local entity IDs, scan visible interactive objects, probe obstacles and plan routes on the engine WayNet. |
| [LiveInteraction.cpp](../src/LiveInteraction.cpp), [LiveStory.cpp](../src/LiveStory.cpp) | Handle Live dialogue and inventory controls. Read flags, existing info records and journal topics without evaluating dialogue conditions. |
| [WorldActions.cpp](../src/WorldActions.cpp), [Dialogue.cpp](../src/Dialogue.cpp), [Trade.cpp](../src/Trade.cpp) | Perform world actions, select dialogue entries and operate merchant views. |
| [Capture.cpp](../src/Capture.cpp), [DxCapture.cpp](../src/DxCapture.cpp) | Read the game renderer's frame. |
| [Input.cpp](../src/Input.cpp), [HeldInput.hpp](../src/HeldInput.hpp), [TestMouse.cpp](../src/TestMouse.cpp) | Track key and button holds, deliver relative mouse motion and keep the desktop pointer available during tests. |
| [Inventory.cpp](../src/Inventory.cpp) | Read and select native inventory entries in gameplay and share category handling with trade. |

CMake compiles each engine-facing translation unit twice. The Classic and Night of the Raven adapters use separate namespaces. Only the matching hook space activates. Keep engine-specific structures inside their adapter. Compile protocol and pipe code once.

## Test in the game locally

Use separate Union installations and the same DLL in both. Record the DLL hash, profile, engine build and report path. Start with a new game or a known test save. Verify the opening interaction, a screenshot after loading and a clean exit. For trading, check an accepted and a refused gold purchase in Gothic II. In Gothic I verify an underpaid offer, a reset and an accepted barter proposal. Use a visible run to verify input and manual handoff when those paths change.

### Live command cards and health bars

On a fresh Gothic II Live session with `--show-commands`, standard HUD, 1920×1080 and a dark background at the upper left, face a healthy NPC who stays in focus during a small turn. Both bars should be at least three quarters full. Capture six gameplay PNGs in order. Take the first before sending any action, the second about 0.5 s after `turn right 120` and the third after another 3.6 s. Capture a stack of four cards from four consecutive `wait 100` steps and the same view 3.6 s later. Open and close the character sheet with B, then take the final shot when the cards have expired.

```powershell
./scripts/check-command-cards.ps1 before.png active.png expired.png stack.png cleared.png resumed.png
```

The check samples the actual health bar fills and card numbers. Neither a positive HP value nor an enabled HUD flag proves the views are still attached.

## GitHub Actions

[CI](../.github/workflows/ci.yml) runs portable tests with Clang address and undefined behavior sanitizers on Linux. A Windows job builds both adapters with the pinned SDK, runs CTest and checks the DLL. GitHub-hosted jobs do not launch Gothic.

Each push to `master` starts [Release GothicTest](../.github/workflows/release.yml). It calls CI once and drafts a GitHub release for that exact commit after both jobs pass. The draft includes **GothicTest.dll** as its only uploaded asset. The notes contain its SHA-256 checksum and commit. Download the DLL directly from the published release.

An ordinary push creates a draft with a build suffix such as `v0.1.0-build.12`. Re-running the same build refreshes its draft and leaves published releases untouched.

For a stable release, update the product version in `CMakeLists.txt` and the changelog, check the DLL locally in both games and commit the changes. Push the matching version tag and `master` together. For example, for version 0.1.1 run these commands from the tested `master` commit.

```sh
git tag v0.1.1
git push --atomic origin master refs/tags/v0.1.1
```

After CI passes, the workflow publishes the draft as the latest release only when the exact tag for the DLL version points to the built commit. Pushing a tag alone does not start the release workflow. The bridge has no npm publication step.

## Third-party components

The bridge compiles with [Union API](https://gitlab.com/union-framework/union-api) and [Gothic API](https://gitlab.com/union-framework/gothic-api). The SDK includes Microsoft Detours, zlib, libogg and libvorbis. [Notices.cmake](../cmake/Notices.cmake) reads the license files from the actual build dependencies and combines them with this project's license. The result is embedded as Windows resource `RCDATA 101` in GothicTest.dll and is available as `build/Notices.txt` after configuration.

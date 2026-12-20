# Native bridge

## Repository skills

Read the relevant guide from this checkout before editing or reviewing C++ code. Keep the bridge compatible with C++17 and the Union x86 ABI when a guide shows newer language features.

- Use [cpp-coding-standards](.agents/skills/cpp-coding-standards/SKILL.md) for ownership, object lifetimes, resource cleanup and error handling. Check how long engine pointers remain valid across frames and world loads.
- Use [cpp-pro](.agents/skills/cpp-pro/SKILL.md) for Union hooks, ABI compatibility, performance and concurrency. Consult its [build guide](.agents/skills/cpp-pro/references/build-tooling.md) for CMake, CTest and sanitizer changes.

## Development and releases

- Publish the raw GothicTest.dll as the sole uploaded release asset. Keep the installation guide, development instructions and protocol reference in the repository. Keep this directory independently buildable. CMake must work with an external Union SDK and no Node, Cargo or sibling source tree. Use x86 MSVC and the C++17 ABI.
- Keep plugin sources and private headers together in `src/`. List each file in the root `CMakeLists.txt` and keep test sources in `tests/`.
- Keep engine-specific code separate from protocol and buffering tests. Verify each supported executable on a dedicated game copy. Never use a player's save as a write target.
- Keep documentation and diagnostics in English. Describe changes to protocol 1 and verify backward compatibility before packaging artifacts.
- Run `scripts/fetch-sdk.ps1`, `build.cmd` and `scripts/check-dll.ps1` from this checkout. GitHub Actions covers compilation, CTest and artifact checks. Keep all game runs local. Pushes to master draft a release with a build suffix. Update the product version in CMakeLists.txt and the changelog for a new stable version.

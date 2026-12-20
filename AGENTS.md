# Native bridge

- Use the repository skills `cpp-coding-standards` for ownership and error paths and `cpp-pro` for ABI, performance and native builds. Look for them in the nearest repository's .agents/skills.
- Publish the raw GothicTest.dll as the sole uploaded release asset. Keep the installation guide, development instructions and protocol reference in the repository. Keep this directory independently buildable. CMake must work with an external Union SDK and no Node, Cargo or sibling source tree. Use x86 MSVC and the C++17 ABI.
- Keep engine-specific code separate from protocol and buffering tests. Verify each supported executable on a dedicated game copy. Never use a player's save as a write target.
- Keep documentation and diagnostics in English. Describe changes to protocol 1 and verify backward compatibility before packaging artifacts.
- Run `scripts/fetch-sdk.ps1`, `build.cmd` and `scripts/check-dll.ps1` from this checkout. GitHub Actions covers compilation, CTest and artifact checks. Keep all game runs local. Pushes to master draft a release with a build suffix. Update the product version in CMakeLists.txt and the changelog for a new stable version.

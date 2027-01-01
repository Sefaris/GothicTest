#include <windows.h>
#include <Union/Hook.h>

// The pointer belongs to the user, including while clicking Next in Studio.
// Ignore grabs and warps only inside a process launched by GothicTest.
namespace {
bool testSession() {
    char id[33]{};
    return GetEnvironmentVariableA("GOTHIC_TEST_SESSION", id, sizeof id) == 32 &&
        strspn(id, "0123456789abcdef") == 32;
}
BOOL WINAPI ignoreClip(const RECT*);
BOOL WINAPI ignorePosition(int, int);
BOOL WINAPI ignorePhysical(int, int);
BOOL WINAPI ignoreBlock(BOOL);

template<class Fn>
auto suppress(const char* api, Fn fn) {
    auto entry = testSession() ? GetProcAddress(GetModuleHandleW(L"user32.dll"), api) : nullptr;
    return Union::CreateHook(reinterpret_cast<void*>(entry), fn, Union::HookType::Hook_Detours);
}

auto clip = suppress("ClipCursor", &ignoreClip);
auto position = suppress("SetCursorPos", &ignorePosition);
auto physical = suppress("SetPhysicalCursorPos", &ignorePhysical);
auto block = suppress("BlockInput", &ignoreBlock);

// Manual play clears the session token before returning to the main loop.
BOOL WINAPI ignoreClip(const RECT* rect) { return testSession() ? TRUE : clip(rect); }
BOOL WINAPI ignorePosition(int x, int y) { return testSession() ? TRUE : position(x, y); }
BOOL WINAPI ignorePhysical(int x, int y) { return testSession() ? TRUE : physical(x, y); }
BOOL WINAPI ignoreBlock(BOOL value) { return testSession() ? TRUE : block(value); }
} // namespace

namespace gothicTest {
bool testMouseSession() {
    // Older Live sessions deliberately did not install these extra hooks.
    // Keep that default; the owner must explicitly opt in to virtual-pointer Live.
    char live[2]{}, opt[2]{};
    const bool external = GetEnvironmentVariableA("GOTHIC_TEST_LIVE", live, 2) == 1 && live[0] == '1';
    return testSession() && (!external ||
        (GetEnvironmentVariableA("GOTHIC_TEST_LIVE_VIRTUAL_MOUSE", opt, 2) == 1 && opt[0] == '1'));
}
bool testFixtureSession() {
    char opt[2]{};
    return testSession() && GetEnvironmentVariableA("GOTHIC_TEST_FIXTURES", opt, 2) == 1 && opt[0] == '1';
}
}

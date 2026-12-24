#include "Channel.hpp"
#include "Dialogue.hpp"
#include "Input.hpp"
#include "Session.hpp"
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>

HOOKSPACE(GameAdapter, GetGameVersion() == GT_VERSION);

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {

template<class Fn>
auto on(unsigned long address, Fn callback) {
    return Union::CreateHook(reinterpret_cast<void*>(address), callback, Union::HookType::Hook_Detours);
}

int __fastcall pressed(zCInput_Win32* input, void* edx, int key);
auto originalPressed = on(addresses.keyPressed, &pressed);
int __fastcall pressed(zCInput_Win32* input, void* edx, int key) {
    if (KeyHold::pressed(key)) return 1;
    return originalPressed(input, edx, key);
}

float __fastcall getState(zCInput_Win32* input, void* edx, unsigned short action);
auto originalState = on(addresses.getState, &getState);
float __fastcall getState(zCInput_Win32* input, void* edx, unsigned short action) {
    if (KeyHold::active(action)) return 1.0f;
    return originalState(input, edx, action);
}

int __fastcall getToggled(zCInput_Win32*, void*, unsigned short);
auto originalToggled = on(addresses.getToggled, &getToggled);
int __fastcall getToggled(zCInput_Win32* input, void* edx, unsigned short action) {
    // Combat checks the initial direction press separately from the held
    // action. The renderer can clear the engine's toggle before that check.
    if (KeyHold::combined(action)) return KeyHold::firstFrame() ? 1 : 0;
    return originalToggled(input, edx, action);
}

// Don't cut to the other speaker for every skipped line.
void __fastcall refresh(oCInformationManager* manager);
auto originalRefresh = on(addresses.cameraRefresh, &refresh);
void __fastcall refresh(oCInformationManager* manager) {
    if (!skippingSpeech()) originalRefresh(manager);
}

bool manualPlay = false;

// Bink plays sound separately from Gothic's music and effects mixers.
bool headless() {
    char value[2]{};
    return GetEnvironmentVariableA("GOTHIC_TEST_HEADLESS", value, 2) == 1 && value[0] == '1';
}

#ifdef GOTHICTEST_G1
int __fastcall video(CGameManager*, void*, zSTRING, int);
auto originalVideo = on(addresses.video, &video);
int __fastcall video(CGameManager* manager, void* edx, zSTRING file, int flags) {
    return headless() ? 1 : originalVideo(manager, edx, file, flags);
}
#else
int __fastcall video(CGameManager*, void*, zSTRING);
auto originalVideo = on(addresses.video, &video);
int __fastcall video(CGameManager* manager, void* edx, zSTRING file) {
    return headless() ? 1 : originalVideo(manager, edx, file);
}
#endif

void __fastcall mousePosition(zCInput_Win32*, void*, float&, float&, float&);
auto originalMousePosition = on(addresses.getMousePos, &mousePosition);
void __fastcall mousePosition(zCInput_Win32* input, void* edx, float& x, float& y, float& wheel) {
    originalMousePosition(input, edx, x, y, wheel);
    if (!manualPlay || !ogame || !player || ogame->inLoadSaveGame || ogame->IsOnPause()
        || player->inventory2.IsOpen() || inDialogue()) return;
    auto camera = ogame->GetCameraAI();
    if (!camera || camera->target != player || camera->inCutsceneMode) return;
    const float gain = gothicTest::mouseGain(ztimer->frameTimeFloat);
    x *= gain;
    y *= gain;
}

void __fastcall menu(CGameManager* manager, void* edx, int save);
auto originalMenu = on(addresses.menu, &menu);
void __fastcall menu(CGameManager* manager, void* edx, int save) {
    char id[33]{};
    if (GetEnvironmentVariableA("GOTHIC_TEST_SESSION", id, sizeof id) != 32 ||
        strspn(id, "0123456789abcdef") != 32) return originalMenu(manager, edx, save);

    static bool started = false;
    if (started) { manager->exitGame = 1; return; }
    started = true;
    try {
        Channel channel(id);
        if (Session(*manager).serve(channel)) {
            manualPlay = true;
            return;
        }
    } catch (const std::exception& e) {
        OutputDebugStringA(e.what());
    }
    manager->exitGame = 1;
}

} // namespace
} // namespace gothicTest::GT_VARIANT

HOOKSPACE(Global, true);

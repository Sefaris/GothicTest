#include "Channel.hpp"
#include "Dialogue.hpp"
#include "Input.hpp"
#include "VirtualMouse.hpp"
#include "LoadingCapture.hpp"
#include "DxCapture.hpp"
#include "Session.hpp"
#include <optional>
#include <intrin.h>
#include <stdexcept>
#include <utility>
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

void __fastcall drawWorld(zCWorld*, void*, zCCamera&);
auto originalWorld = on(addresses.worldRender, &drawWorld);
void __fastcall drawWorld(zCWorld* world, void* edx, zCCamera& camera) {
    CameraOverride view(*world, camera);
    originalWorld(world, edx, camera);
}

using InputChar = decltype(std::declval<zCInput_Win32&>().GetChar());
InputChar __fastcall readChar(zCInput_Win32*, void*);
auto originalChar = on(addresses.getChar, &readChar);
InputChar __fastcall readChar(zCInput_Win32* input, void* edx) {
    const int value = TextInput::take();
    return value < 0 ? originalChar(input, edx) : static_cast<InputChar>(value);
}

int __fastcall pressed(zCInput_Win32* input, void* edx, int key);
auto originalPressed = on(addresses.keyPressed, &pressed);
int __fastcall pressed(zCInput_Win32* input, void* edx, int key) {
    if (key == MOUSE_BUTTONLEFT || key == MOUSE_BUTTONRIGHT || key == MOUSE_BUTTONMID) {
        if (auto* sample = PointerSource::renderSample(input)) {
            if (key != MOUSE_BUTTONLEFT) return 0;
            return sample->readLeft();
        }
    }
    if (KeyHold::pressed(key)) return 1;
    return originalPressed(input, edx, key);
}

float __fastcall getState(zCInput_Win32* input, void* edx, unsigned short action);
auto originalState = on(addresses.getState, &getState);
float __fastcall getState(zCInput_Win32* input, void* edx, unsigned short action) {
    if (KeyHold::active(action)) {
#ifndef GOTHICTEST_G1
        // The pre-existing GetState hook is enough; no second detour.
        const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
        if (action == GAME_DOWN && caller == ravenMobDownReturn && player && player->GetInteractMob())
            mobInputTrace().read(mobReadAtVerifiedSite(caller, true, true, mobReleaseTraceSupported()));
#endif
        return 1.0f;
    }
    return originalState(input, edx, action);
}

int __fastcall getToggled(zCInput_Win32*, void*, unsigned short);
auto originalToggled = on(addresses.getToggled, &getToggled);
int __fastcall getToggled(zCInput_Win32* input, void* edx, unsigned short action) {
    // Combat checks the initial direction press separately from the held
    // action. The renderer can clear the engine's toggle before that check.
    if (KeyHold::active(action)) return KeyHold::actionEdge(action) ? 1 : 0;
    return originalToggled(input, edx, action);
}

int __fastcall keyToggled(zCInput_Win32*, void*, int);
auto originalKeyToggled = on(addresses.keyToggled, &keyToggled);
int __fastcall keyToggled(zCInput_Win32* input, void* edx, int key) {
    if (KeyHold::pressed(key)) return KeyHold::keyEdge(key) ? 1 : 0;
    return originalKeyToggled(input, edx, key);
}

// The engine pumps with the physical device disabled. Only render-time
// consumers on this thread can see the temporary virtual device.
// UpdateDInput is listed as int __cdecl (void) in both SDK Names.txt files.
// Observe the normal pump only. Its return does not imply a hardware report.
int __cdecl observeInputUpdate();
#ifdef GOTHICTEST_G1
constexpr unsigned long inputUpdate = 0x004C7D10;
#else
constexpr unsigned long inputUpdate = 0x004D3A90;
#endif
auto originalUpdate = on(testMouseSession() ? inputUpdate : 0, &observeInputUpdate);
int __cdecl observeInputUpdate() {
    const int result = originalUpdate();
    if (auto* source = PointerSource::current; source && source->refreshing)
        ++source->refreshing->inputUpdates;
    return result;
}

int __fastcall deviceEnabled(zCInput_Win32*, void*, zTInputDevice);
auto originalEnabled = on(testMouseSession() ? addresses.getDeviceEnabled : 0, &deviceEnabled);
int __fastcall deviceEnabled(zCInput_Win32* input, void* edx, zTInputDevice device) {
    const auto enabled = originalEnabled(input, edx, device);
    if (device == zINPUT_MOUSE) {
        if (auto* source = PointerSource::active(input)) source->deviceChecked = true;
        if (auto* sample = PointerSource::renderSample(input)) {
            if (enabled) {
                PointerSource::current->cancelled = true;
                return 0;
            }
            ++sample->deviceReads;
            return 1;
        }
    }
    return enabled;
}

void __fastcall setDevice(zCInput_Win32*, void*, zTInputDevice, int);
auto originalSetDevice = on(testMouseSession() ? addresses.setDeviceEnabled : 0, &setDevice);
void __fastcall setDevice(zCInput_Win32* input, void* edx, zTInputDevice device, int onOff) {
    if (device == zINPUT_MOUSE && onOff) {
        if (auto* source = PointerSource::active(input)) {
            source->cancelled = true;
            return;
        }
    }
    originalSetDevice(input, edx, device, onOff);
}

// Some plugins poll the mouse directly instead of querying logical actions.
int __fastcall mouseLeft(zCInput_Win32*, void*);
int __fastcall mouseMiddle(zCInput_Win32*, void*);
int __fastcall mouseRight(zCInput_Win32*, void*);
auto originalLeft = on(addresses.mouseLeft, &mouseLeft);
auto originalMiddle = on(addresses.mouseMiddle, &mouseMiddle);
auto originalRight = on(addresses.mouseRight, &mouseRight);
int __fastcall mouseLeft(zCInput_Win32* input, void* edx) {
    if (auto* sample = PointerSource::renderSample(input)) {
        return sample->readLeft();
    }
    return KeyHold::pressed(MOUSE_BUTTONLEFT) ? 1 : originalLeft(input, edx);
}
int __fastcall mouseMiddle(zCInput_Win32* input, void* edx) {
    if (PointerSource::renderSample(input)) return 0;
    return KeyHold::pressed(MOUSE_BUTTONMID) ? 1 : originalMiddle(input, edx);
}
int __fastcall mouseRight(zCInput_Win32* input, void* edx) {
    if (PointerSource::renderSample(input)) return 0;
    return KeyHold::pressed(MOUSE_BUTTONRIGHT) ? 1 : originalRight(input, edx);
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
    if (auto* sample = PointerSource::renderSample(input)) {
        sample->readPosition(x, y, wheel);
        return;
    }
    if (MouseMove::read(x, y, wheel)) return;
    originalMousePosition(input, edx, x, y, wheel);
    if (!manualPlay || !ogame || !player || ogame->inLoadSaveGame || ogame->IsOnPause()
        || player->inventory2.IsOpen() || inDialogue()) return;
    auto camera = ogame->GetCameraAI();
    if (!camera || camera->target != player || camera->inCutsceneMode) return;
    const float gain = gothicTest::mouseGain(ztimer->frameTimeFloat);
    x *= gain;
    y *= gain;
}

void __fastcall progressDraw(zCViewProgressBar*, void*);
auto originalProgressDraw = on(addresses.progressDraw, &progressDraw);
void __fastcall progressDraw(zCViewProgressBar* bar, void* edx) {
    auto* loading = LoadingCapture::active();
    if (!loading || !ogame || !ogame->load_screen || bar != ogame->progressBar)
        return originalProgressDraw(bar, edx);
    const int percent = bar->percent;
    FrameCapture frame(loading->needsImage());
    originalProgressDraw(bar, edx);
    loading->record(percent);
}

int __fastcall menuRun(zCMenu*, void*);
auto originalMenuRun = on(addresses.menuRun, &menuRun);
int __fastcall menuRun(zCMenu* menu, void* edx) {
    if (const auto result = Session::runStatus(*menu)) return *result;
    return originalMenuRun(menu, edx);
}

// The game manager chooses the menu mode when handling Esc. Capture its
// synchronous Menu call before it enters the blocking menu loop.
struct EscapeRequest {
    CGameManager* manager;
    std::optional<int> mode;
};
thread_local EscapeRequest* escapeRequest = nullptr;

void __fastcall menu(CGameManager* manager, void* edx, int save);
auto originalMenu = on(addresses.menu, &menu);
void __fastcall menu(CGameManager* manager, void* edx, int save) {
    if (escapeRequest && escapeRequest->manager == manager) {
        escapeRequest->mode = save;
        return;
    }
    char id[33]{};
    if (GetEnvironmentVariableA("GOTHIC_TEST_SESSION", id, sizeof id) != 32 ||
        strspn(id, "0123456789abcdef") != 32) return originalMenu(manager, edx, save);

    static bool started = false;
    // A raw Escape can dismiss an overlay. Opening the pause menu uses
    // the separate escapeRequest path above, never a second test session.
    if (started && KeyHold::pressed(KEY_ESCAPE)) return;
    if (started) { manager->exitGame = 1; return; }
    started = true;
    try {
        Channel channel(id);
        if (Session(*manager, channel).serve()) {
            manualPlay = true;
            return;
        }
    } catch (const std::exception& e) {
        OutputDebugStringA(e.what());
    }
    manager->exitGame = 1;
}

} // namespace

int escapeMenuMode(CGameManager& manager) {
    EscapeRequest request{&manager, {}};
    struct Reset {
        ~Reset() { escapeRequest = nullptr; }
    } reset;
    escapeRequest = &request;
    manager.HandleEvent(KEY_ESCAPE);
    if (!request.mode) throw std::runtime_error("The game did not open a menu for Esc");
    return *request.mode;
}

} // namespace gothicTest::GT_VARIANT

HOOKSPACE(Global, true);

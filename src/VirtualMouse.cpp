#include "VirtualMouse.hpp"
#include "PublicPointer.hpp"
#include "Session.hpp"
#include "Capture.hpp"
#include "Channel.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include <chrono>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
bool ownedWindow(HWND window) {
    DWORD pid = 0;
    return window && window == hWndApp && IsWindow(window) && !IsIconic(window) &&
        GetWindowThreadProcessId(window, &pid) && pid == GetCurrentProcessId();
}
bool foreground(HWND window) {
    return ownedWindow(window) && GetForegroundWindow() == window && IsWindowVisible(window);
}
}

PointerSample* PointerSource::renderSample(const void* device) {
    return observe(device, [&](void* window) {
        const auto hwnd = static_cast<HWND>(window);
        const bool focused = foreground(hwnd);
        if (!focused) current->sample->focused = false;
        return device == zinput && (current->allowBackground ? ownedWindow(hwnd) : focused);
    });
}
bool PointerSource::authorized() {
    return zinput && renderSample(zinput) != nullptr;
}

Reply Session::virtualMouse(const Command& command) {
    const bool menu = command.name == "menu";
    const bool paused = command.name == "paused";
    const auto window = hWndApp;
    auto* const input = zinput;
    auto* const game = ogame;
    auto* const hero = loaded_ ? player : nullptr;
    auto* const world = loaded_ && game ? game->GetGameWorld() : nullptr;
    auto* const screen = menus_.empty() ? nullptr : menus_.back().screen;
    const bool ownedLive = externalClock_ && testMouseSession();
    if ((!ownedLive && (externalClock_ || !visible_)) || !testMouseSession() ||
        (ownedLive && menu) || !input || physicalMouse_.requested() || video_ ||
        status_ || !held_.empty() || journal_ || view_.pose || view_.hideHud || titleView_.pose ||
        menu != (screen != nullptr) || (!menu && !loaded_))
        throw std::runtime_error("Virtual mouse requires an idle headed classic or opted-in owned Live world/paused surface");
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    PointerSource source{input, window};
    source.allowBackground = ownedLive;
    const unsigned generation = ownedLive ? LiveWorld::generation() : 0;
    if (ownedLive && !generation) throw std::runtime_error("Live generation unavailable");
    const auto same = [&] { return input == zinput; };
    const auto enabled = [&] { return input->GetDeviceEnabled(zINPUT_MOUSE) != 0; };
    auto guard = [&] {
        if (!same() || source.cancelled || !(ownedLive ? ownedWindow(window) : foreground(window)) ||
            (ownedLive && LiveWorld::generation() != generation))
            throw std::runtime_error("Virtual mouse lost focus or input isolation");
        if (!channel_.connected() || manager_.exitGame || std::chrono::steady_clock::now() >= limit)
            throw std::runtime_error("Virtual mouse interrupted or timed out");
        if (ogame != game || (loaded_ && (!game || !world || !hero || player != hero ||
            game->GetGameWorld() != world || game->inLoadSaveGame || game->load_screen ||
            (game->IsOnPause() != 0) != (paused || menu) || inDialogue() || hero->inventory2.IsOpen())))
            throw std::runtime_error("Virtual mouse world or pause changed");
        if (screen != zCMenu::GetActive() || (menu && (!screen->m_screenInitDone ||
            menus_.empty() || screen != menus_.back().screen || screen->forcedSelAction ||
            screen->m_exitState != zCMenu::NONE)) ||
            (zCConsole::cur_console && zCConsole::cur_console->IsVisible()) ||
            input->KeyPressed(KEY_ESCAPE))
            throw std::runtime_error("Virtual mouse menu or input changed");
    };
    guard();
    if (input->KeyPressed(MOUSE_BUTTONLEFT) || input->GetMouseButtonPressedLeft())
        throw std::runtime_error("Release left mouse before virtual input");

    std::vector<PointerSample> samples;
    const bool before = isolatedMouse(same, enabled,
        [&](bool value) { input->SetDeviceEnabled(zINPUT_MOUSE, value ? 1 : 0); }, [&] {
        PointerSource::Bind bind(source);
        samples = pointerGesture(mouseSequence_, command.number != 0, command.deltas, [&](PointerSample& sample) {
            guard();
            sample.focused = foreground(window);
            if (!pumpMessages()) throw std::runtime_error("Session lost");
            guard();
            source.deviceChecked = false;
            if (enabled() || !source.deviceChecked)
                throw std::runtime_error("Cannot confirm physical mouse isolation before input refresh");
            // Refresh first, then arm. A read during the pump cannot acknowledge
            // this render's delta. ProcessInputEvents does not prove a raw poll.
            source.refreshing = &sample;
            input->ProcessInputEvents();
            source.refreshing = nullptr;
            guard();
            if (enabled()) throw std::runtime_error("Mouse active after input refresh");
            source.sample = &sample;
            {
            PublicPointer::Render pointer(&PointerSource::authorized);
            if (menu) {
                renderFrame(capture_, nullptr, [&] {
                    screen->Render();
                    KeyHold::endFrame();
                });
            } else if (paused) {
                beforePause_.reset();
                renderFrame(capture_, nullptr, [&] {
                    view_.render();
                    if (ogame != game || player != hero || game->GetGameWorld() != world)
                        throw std::runtime_error("Paused world changed during render");
                    alpha_ = readAlphaStats();
                    game->RenderBlit();
                    KeyHold::endFrame();
                });
                ++frame_;
            } else {
                advance(1);
            }
            }
            source.sample = nullptr;
            sample.focused = sample.focused && foreground(window);
            guard();
            if (enabled()) throw std::runtime_error("Mouse active after render");
        });
    });
    guard();
    const auto state = menu ? inspectMenu(nullptr, journalFocus_) :
        (ownedLive ? modalState() : inspect({Action::State}, frame_, alpha_));
    std::optional<bool> pauseState;
    if (loaded_) pauseState = game->IsOnPause() != 0;
    return pointerReceipt(command, before, pauseState, samples, state, ownedLive);
}
} // namespace gothicTest::GT_VARIANT

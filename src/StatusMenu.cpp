#include "Session.hpp"
#include "Channel.hpp"
#include "Inspect.hpp"
#include <exception>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

namespace {
// OpenScreen_Status calls Run synchronously inside the opening key event.
// The engine owns the screen and processes its input when Run returns.
struct KeyDispatch {
    Session& session;
    std::unique_ptr<KeyHold>& pulse;
    int frames;
    bool opened = false;
    std::exception_ptr error;
};
thread_local KeyDispatch* current = nullptr;
}

void Session::dispatchKeys(const Command& command) {
    const bool down = command.action == Action::KeyDown;
    const int frames = down ? 1 : command.number;
    std::vector<GameKey> codes;
    if (down) {
        codes = gameplayKeys(command.name);
    } else {
        for (const auto& name : command.keys) {
            const auto binding = gameplayKeys(name);
            codes.insert(codes.end(), binding.begin(), binding.end());
        }
    }
    auto pulse = std::make_unique<KeyHold>(codes);
    if (down) held_.emplace(codes.front().holdId(), std::move(pulse));

    if (status_) {
        for (const auto& key : codes) {
            if (!key.code) continue;
            status_->HandleEvent(key.code);
            if (status_->m_exitState != zCMenu::NONE) {
                // The outer dispatch renders the last tick in the world. For
                // keydown that is the only tick, for a pulse it is the release.
                if (pulse) advance(frames);
                return;
            }
        }
    } else {
        KeyDispatch request{*this, pulse, frames};
        struct Reset { ~Reset() { current = nullptr; } } reset;
        current = &request;
        for (const auto& key : codes) {
            if (!key.code) continue;
            zCInputCallback::DoEvents(key.code);
            if (request.error) std::rethrow_exception(request.error);
            if (request.opened) {
                // Reply to the closing key only after the engine has applied the code.
                if (!deferred_) advance(1);
                return;
            }
        }
    }
    renderKeys(pulse, frames);
}

void Session::renderKeys(std::unique_ptr<KeyHold>& pulse, int frames) {
    advance(frames);
    if (pulse) {
        pulse.reset();
        advance(1);
    }
}

std::optional<int> Session::runStatus(zCMenu& menu) {
    if (!current || current->opened || !(menu.GetName() == "MENU_STATUS")) return std::nullopt;
    current->opened = true;
    try {
        current->session.statusLoop(menu, current->pulse, current->frames);
    } catch (...) {
        current->error = std::current_exception();
    }
    return menu.m_exitState == zCMenu::NONE ? zCMenu::BACK : menu.m_exitState;
}

void Session::statusLoop(zCMenu& menu, std::unique_ptr<KeyHold>& pulse, int frames) {
    zCMenu::activeList.InsertEnd(&menu);
    menu.Activate();
    menu.Enter();
    status_ = &menu;
    struct Leave {
        zCMenu*& screen;
        ~Leave() {
            screen->Leave();
            zCMenu::activeList.RemoveOrder(screen);
            screen = nullptr;
        }
    } leave{status_};
    renderKeys(pulse, frames);
    Reply reply = inspect({Action::State}, frame_, alpha_, true);
    std::string line;
    while (menu.m_exitState == zCMenu::NONE) {
        channel_.send(reply);
        if (!channel_.receive(line)) {
            deferred_ = Command{Action::Quit};
            return;
        }
        try {
            auto command = parse(line);
            switch (command.action) {
            case Action::Quit: case Action::Play: case Action::Load: case Action::NewGame:
                // A world change must wait until the game has destroyed the screen.
                deferred_ = std::move(command);
                return;
            case Action::Key: case Action::KeyDown: case Action::KeyUp: case Action::ReleaseKeys:
            case Action::Advance: case Action::CommandCard:
            case Action::Shot: case Action::StartVideo: case Action::StopVideo:
            case Action::State: case Action::Npc: case Action::Global: case Action::Item:
                reply = run(command);
                break;
            default:
                throw std::runtime_error("Close the character screen first");
            }
        } catch (const std::exception& e) {
            reply = {"{\"error\":" + quote(e.what()) + "}"};
        }
    }
}

} // namespace gothicTest::GT_VARIANT

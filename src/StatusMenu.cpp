#include "Session.hpp"
#include "Channel.hpp"
#include "Inspect.hpp"
#include "DocumentModalEngine.hpp"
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
            if (status_->GetName() == "MENU_LOG") {
                if (zCMenu::GetActive() != status_) throw std::runtime_error("Another menu is active");
                auto& log = *static_cast<oCMenu_Log*>(status_);
                navigateJournal(log, journalFocus_, key.code);
                if (log.forcedSelAction && (log.forceSelAction == SEL_ACTION_BACK || log.forceSelAction == SEL_ACTION_CLOSE)) {
                    log.forcedSelAction = 0;
                    log.HandleSelAction(log.forceSelAction, log.forceSelAction_S, log.forceSelActionItem);
                }
            } else status_->HandleEvent(key.code);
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
    if (!current || current->opened || (!(menu.GetName() == "MENU_STATUS") && !(menu.GetName() == "MENU_LOG"))) return std::nullopt;
    current->opened = true;
    try {
        current->session.statusLoop(menu, current->pulse, current->frames);
    } catch (...) {
        current->error = std::current_exception();
    }
    return menu.m_exitState == zCMenu::NONE ? zCMenu::BACK : menu.m_exitState;
}

Reply Session::documentState() {
    const auto doc = observeDocument();
    const auto generation = LiveWorld::generation();
    const auto revision = documentRevision_.update(doc, generation, frame_);
    const auto kind = documentKindName(doc.kind);
    return {std::string("{\"supported\":") + (doc.supported ? "true" : "false") +
        ",\"open\":" + (doc.supported ? (doc.open ? "true" : "false") : "null") +
        ",\"top\":" + (doc.supported ? (doc.top ? "true" : "false") : "null") +
        ",\"closeable\":" + (doc.closeable() ? "true" : "false") +
        ",\"kind\":" + (kind ? quote(kind) : "null") +
        ",\"revision\":" + (revision ? std::to_string(revision) : "null") +
        ",\"stateGeneration\":" + std::to_string(generation) +
        ",\"tick\":" + std::to_string(frame_) +
        ",\"movementLocked\":" + (doc.supported ? (player->IsMovLock() ? "true" : "false") : "null") + "}"};
}

Reply Session::modalState() {
    const bool log = status_ && status_->GetName() == "MENU_LOG";
    auto reply = inspect({Action::State}, frame_, alpha_, status_ && !log);
    if (mouseAllowed_) {
        reply.json.pop_back();
        reply.json += physicalMouse_.requested() ? ",\"physicalMouseActive\":true}" : ",\"physicalMouseActive\":false}";
    }
    if ((externalClock_ || npcFrames_) && LiveWorld::generation()) {
        liveWorld_.bind();
        reply.json.pop_back();
        reply.json += ",\"stateGeneration\":" + std::to_string(LiveWorld::generation()) + "}";
    }
    if (externalClock_ && LiveWorld::generation()) {
        const auto doc = documentState();
        reply.json.pop_back();
        const auto generation = LiveWorld::generation();
        const auto input = status_ ? 0u : publicModal_.current(generation, frame_);
        reply.json += ",\"publicModal\":";
        const bool scopedBack = input == 3 && scopedModalBackAllowed();
        if (!input) reply.json += "null";
        else reply.json += "{\"tick\":" + std::to_string(frame_) +
            ",\"stateGeneration\":" + std::to_string(generation) +
            ",\"backKey\":" + (input == 2 || scopedBack ? "\"esc\"" : "null") +
            (scopedBack ? ",\"backMethod\":\"scoped\"" : "") + "}";
        // HUD visibility is independent of input ownership.
        reply.json += ",\"document\":" + doc.json + ",\"worldView\":{\"paused\":" +
            (ogame->IsOnPause() ? "true" : "false") + ",\"showPlayerStatus\":" +
            (ogame->GetShowPlayerStatus() ? "true" : "false") + "}}";
    }
    if (log && zCMenu::GetActive() == status_) {
        const auto view = inspectMenu(static_cast<oCMenu_Log*>(status_), journalFocus_);
        reply.json.pop_back();
        reply.json += ",\"journalScreen\":" + view.json + "}";
    }
    return reply;
}

void Session::statusLoop(zCMenu& menu, std::unique_ptr<KeyHold>& pulse, int frames) {
    zCMenu::activeList.InsertEnd(&menu);
    menu.Activate();
    menu.Enter();
    status_ = &menu;
    journalFocus_ = JournalFocus::Tabs;
    struct Leave {
        zCMenu*& screen;
        JournalFocus& focus;
        ~Leave() {
            if (screen->GetName() == "MENU_LOG") leaveJournal(*static_cast<oCMenu_Log*>(screen), focus);
            screen->Leave();
            zCMenu::activeList.RemoveOrder(screen);
            screen = nullptr;
        }
    } leave{status_, journalFocus_};
    renderKeys(pulse, frames);
    Reply reply = modalState();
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
            case Action::Live:
                if (command.name != "physicalmouse" || command.keys.size() != 1 || command.keys.front() == "on")
                    throw std::runtime_error("Close the character screen first");
                reply = run(command);
                break;
            case Action::Quit: case Action::Play: case Action::Load: case Action::NewGame:
                // A world change must wait until the game has destroyed the screen.
                deferred_ = std::move(command);
                return;
            case Action::Key: case Action::KeyDown: case Action::KeyUp: case Action::ReleaseKeys:
            case Action::Advance: case Action::CommandCard: case Action::Overlay: case Action::SaveSlots:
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

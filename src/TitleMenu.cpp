#include "Session.hpp"
#include "Capture.hpp"
#include "Channel.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include "Input.hpp"
#include <chrono>
#include <optional>
#include <stdexcept>
#include <thread>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

void Session::leaveMenu(bool resumeParent) {
    auto* menu = menus_.back().screen;
    menus_.pop_back();
    const bool exclusive = (menu->flags & MN_EXCLUSIVE) != 0;
    menu->Leave();
    zCMenu::activeList.RemoveOrder(menu);
    // The log screen owns its menu. Only menus obtained from Create need Release here.
    if (!journal_ || menu != journal_->m_pLogMenu) menu->Release();
    if (resumeParent && !menus_.empty() && exclusive) {
        // ScreenInit rebuilds the items and selects the default. Never keep
        // an item pointer across ScreenDone and ScreenInit.
        const auto& parent = menus_.back();
        parent.screen->ScreenInit();
        auto& items = parent.screen->m_listItems;
        if (parent.selection >= 0 && parent.selection < items.GetNumInList())
            parent.screen->SetActiveItem(items[parent.selection]);
    }
}

void Session::closeMenus() {
    titleView_ = {};
    // A disconnected client or a switch to manual play can skip the usual ESCs.
    if (journal_ && journalFocus_ != JournalFocus::Tabs)
        leaveJournal(*journal_->m_pLogMenu, journalFocus_);
    // Reinitializing the parent during a terminal action can clear a mod's pending choice.
    while (!menus_.empty()) leaveMenu(false);
    journal_.reset();
    journalFocus_ = JournalFocus::Tabs;
    if (pausedMenu_) {
        pausedMenu_ = false;
        zCMenu::inGameMenu = previousMenuMode_;
        manager_.PostMenu(zSTRING(""));
        ogame->SetShowPlayerStatus(previousHud_);
        if (ogame->IsOnPause()) ogame->Unpause();
    }
}

Reply Session::menu(const Command& command) {
    bool waitForAction = false;
    std::optional<KeyHold> key;
    std::optional<MouseMove> motion;
    auto menuInput = [&]() {
        if (command.name == "mousemove") {
            motion.emplace(command.x, command.z);
            return 0;
        }
        const int event = menuKeyCode(command.name);
        // A wheel notch is one event, without a held state or a second dispatch.
        if (event == MOUSE_WHEELUP || event == MOUSE_WHEELDOWN)
            motion.emplace(0, 0, event == MOUSE_WHEELUP ? 1 : -1);
        else if (event)
            key.emplace(event);
        return event;
    };
    auto startGame = [&](zCMenu& menu, zCMenuItem* item) -> Reply {
        key.reset();
        // Run the same selection callback as the native menu loop before teardown.
        menu.HandleSelAction(SEL_ACTION_CLOSE, zSTRING("NEW_GAME"), item);
        loading_.reset();
        load(0);
        auto state = inspect({Action::State}, frame_, alpha_);
        return {R"({"name":"","item":null,"label":null,"started":)" + state.json + "}"};
    };
    constexpr std::size_t maxDepth = 16;
    auto activate = [&](zCMenu* next) {
        if (!next) throw std::runtime_error("Menu unavailable");
        // Match HandleSelAction: only exclusive children replace the parent's views.
        if (!menus_.empty() && (next->flags & MN_EXCLUSIVE)) {
            auto& parent = menus_.back();
            parent.selection = parent.screen->m_mainSel;
            parent.screen->ScreenDone();
        }
        menus_.push_back({next});
        // Step the engine's Run loop on demand, leaving the pipe responsive.
        zCMenu::activeList.InsertEnd(next);
        next->Activate();
        next->Enter();
    };
    auto enter = [&](const zSTRING& name) {
        if (menus_.size() >= maxDepth) throw std::runtime_error("Menu nesting limit reached");
        activate(zCMenu::Create(name));
    };
    if (command.name == "pause" || command.name == "escape" || command.name == "journal") {
        if (!menus_.empty()) throw std::runtime_error("Menu already open");
        if (!loaded_ || !ogame || !player || ogame->IsOnPause() || ogame->inLoadSaveGame ||
            inDialogue() || player->inventory2.IsOpen())
            throw std::runtime_error("Pause requires active gameplay outside dialogue and inventory");
        // The menu replaces the front buffer. Resuming must not tick the game just
        // to redraw it. Reuse this frame across repeated pauses on the same tick.
        if (capture_ && !beforePause_) beforePause_ = capture();
        menus_.reserve(maxDepth);
        previousHud_ = ogame->GetShowPlayerStatus();
        previousMenuMode_ = zCMenu::inGameMenu;
        const int mode = command.name == "escape" ? escapeMenuMode(manager_) : 1;
        ogame->SetShowPlayerStatus(0);
        ogame->Pause();
        manager_.PreMenu();
        zCMenu::inGameMenu = mode;
        pausedMenu_ = true;
        try {
            if (command.name == "journal") {
                journal_ = std::make_unique<oCLogScreen>();
                activate(journal_->m_pLogMenu);
                populateJournal(*journal_->m_pLogMenu);
            } else enter(zSTRING("MENU_MAIN"));
        } catch (...) {
            closeMenus();
            throw;
        }
    } else if (command.name == "open") {
        if (loaded_) throw std::runtime_error("Start menu requires a fresh session");
        if (!menus_.empty()) throw std::runtime_error("Menu already open");
        menus_.reserve(maxDepth);
        if (!manager_.gameSession || !screen) throw std::runtime_error("Title screen unavailable");
        manager_.gameSession->SetShowPlayerStatus(0);
        // Mod render callbacks can still attach views to initScreen. Session::load
        // closes it after PostMenu, once the title menu has finished.
        manager_.PreMenu();
        zCMenu::inGameMenu = 0;
        enter(zSTRING("MENU_MAIN"));
    } else if (command.name == "camera" || command.name == "resetCamera") {
        if (loaded_ || menus_.empty()) throw std::runtime_error("Open the title menu first");
        if (command.name == "camera") titleView_.pose = command.pose;
        else titleView_.pose.reset();
    } else if (journal_) {
        const int event = menuInput();
        if (event == KEY_ESCAPE && journalFocus_ == JournalFocus::Tabs) {
            closeMenus();
            return {R"({"name":"","item":null,"label":null})"};
        }
        auto& log = *journal_->m_pLogMenu;
        navigateJournal(log, journalFocus_, event);
        if (journalFocus_ == JournalFocus::Tabs) {
            if (log.forcedSelAction && (log.forceSelAction == SEL_ACTION_BACK ||
                                       log.forceSelAction == SEL_ACTION_CLOSE)) {
                log.forcedSelAction = 0;
                log.HandleSelAction(log.forceSelAction, log.forceSelAction_S, log.forceSelActionItem);
            }
            if (log.m_exitState == zCMenu::BACK || log.m_exitState == zCMenu::FINISHED) {
                closeMenus();
                return {R"({"name":"","item":null,"label":null,"resumed":true})"};
            }
        }
    } else {
        if (menus_.empty()) throw std::runtime_error("Open the main menu first");
        auto* current = menus_.back().screen;
        const int event = menuInput();
        const bool confirm = event == KEY_RETURN || event == KEY_NUMPADENTER;
        bool execute = confirm;
        if (event == KEY_ESCAPE) {
            if (menus_.size() > 1) {
                leaveMenu();
            } else if (pausedMenu_) {
                closeMenus();
                return {R"({"name":"","item":null,"label":null})"};
            } else {
                // Let the mod handle title ESC. Step a queued submenu without
                // entering Run() or letting a terminal action end the session.
                const auto previousExit = current->m_exitState;
                current->HandleEvent(KEY_ESCAPE);
                const auto exitState = current->m_exitState;
                current->m_exitState = previousExit;
                if (current->forcedSelAction) {
                    const auto action = current->forceSelAction;
                    const auto target = current->forceSelAction_S;
                    current->forcedSelAction = 0;
                    current->forceSelAction = SEL_ACTION_UNDEF;
                    current->forceSelAction_S = "";
                    current->forceSelActionItem = nullptr;
                    if (exitState != zCMenu::GO || action != SEL_ACTION_STARTMENU)
                        throw std::runtime_error("Unsupported title ESC action");
                    enter(target);
                } else if (exitState != previousExit) {
                    throw std::runtime_error("ESC would close the title menu");
                }
            }
        } else if (event && !confirm) {
            // Save previews, mod shortcuts and option changes all use the same event path.
            const auto previousExit = current->m_exitState;
#ifdef GOTHICTEST_G1
            constexpr auto executeEvent = EVENT_EXECUTE;
#else
            constexpr auto executeEvent = MENU_EVENT_EXECUTE;
#endif
            current->eventOccured[executeEvent] = 0;
            current->HandleEvent(event);
            if (current->m_exitState == zCMenu::BACK || current->m_exitState == zCMenu::FINISHED) {
                if (menus_.size() > 1) leaveMenu();
                else if (pausedMenu_) {
                    closeMenus();
                    return {R"({"name":"","item":null,"label":null,"resumed":true})"};
                } else {
                    current->m_exitState = previousExit;
                    throw std::runtime_error("Shortcut would close the title menu");
                }
            } else if (current->forcedSelAction && current->forceSelAction == SEL_ACTION_STARTMENU) {
                const auto target = current->forceSelAction_S;
                current->forcedSelAction = 0;
                current->forceSelActionItem = nullptr;
                enter(target);
            } else if (current->eventOccured[executeEvent]) {
                // Consume a native activation once, without starting a blocking Run() loop.
                current->eventOccured[executeEvent] = 0;
                execute = true;
            }
        }
        if (execute) {
            auto* item = current->GetActiveItem();
            if (!item) throw std::runtime_error("No active menu item");
            const auto action = item->GetSelActionType(0);
            if (action == SEL_ACTION_STARTMENU) enter(item->GetSelActionString(0));
            else if (action == SEL_ACTION_BACK && menus_.size() > 1) leaveMenu();
            else if (!loaded_ && !pausedMenu_ && (action == SEL_ACTION_UNDEF ||
                     (action == SEL_ACTION_CLOSE && item->GetSelActionString(0) == "NEW_GAME"))) {
                // A custom selector can consume Return and queue NEW_GAME during its transition.
                if (confirm) current->HandleEvent(event);
                if (action == SEL_ACTION_CLOSE && !current->forcedSelAction)
                    return startGame(*current, current->GetActiveItem());
                waitForAction = true;
            } else throw std::runtime_error("Only submenu navigation and title NEW_GAME are supported");
        }
    }
    // Menu commands count actual renders. Leave the gameplay clock untouched,
    // including any fractional render carried over at 60 fps.
    const int frames = command.number;
    auto* const recording = video_.get();
    const bool paceMenu = recording && !recording->hasAudio();
    auto deadline = std::chrono::steady_clock::now();
    const auto transitionEnd = deadline + std::chrono::seconds(1);
    for (int i = 0; i < frames || (waitForAction && std::chrono::steady_clock::now() < transitionEnd); ++i) {
        if (visible_ && !pumpMessages()) throw std::runtime_error("Session lost");
        renderFrame(capture_ && i >= frames - 1, recording, [this] {
            if (titleView_.pose) titleView_.render(menus_.back().screen);
            else menus_.back().screen->Render();
            KeyHold::endFrame();
        });
        if (command.name == "camera" && !titleView_.drawn) {
            titleView_.pose.reset();
            throw std::runtime_error("Title menu did not render a 3D camera");
        }
        auto* current = menus_.back().screen;
        if (!loaded_ && !pausedMenu_ && current->forcedSelAction &&
            current->forceSelAction == SEL_ACTION_CLOSE && current->forceSelAction_S == "NEW_GAME") {
            auto* item = current->forceSelActionItem;
            current->forcedSelAction = 0;
            current->forceSelAction = SEL_ACTION_UNDEF;
            current->forceSelAction_S = "";
            current->forceSelActionItem = nullptr;
            return startGame(*current, item);
        }
        // Native menu animations follow wall time. Audio already paces its own frames.
        if (paceMenu) {
            deadline += frameInterval(1, recording->clock.fps);
            std::this_thread::sleep_until(deadline);
        } else if (waitForAction && !recording) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return inspectMenu(journal_ ? journal_->m_pLogMenu : nullptr, journalFocus_);
}

} // namespace gothicTest::GT_VARIANT

#include "Session.hpp"
#include "SaveSlots.hpp"
#include "MobSafety.hpp"
#include "DocumentModalEngine.hpp"
#include "ShutdownTrace.hpp"
#include "Capture.hpp"
#include "CaptureEvidence.hpp"
#include <cwchar>
#include "Channel.hpp"
#include "DxCapture.hpp"
#include "Dialogue.hpp"
#include "Trade.hpp"
#include "WorldActions.hpp"
#include "WorldChange.hpp"
#include "VirtualMouse.hpp"
#include "Input.hpp"
#include "Inventory.hpp"
#include "Inspect.hpp"
#include <chrono>
#include <optional>
#include <stdexcept>
#include <thread>
#include <utility>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
// Keep scripted movement and dialogue independent of the renderer's FPS.
class FixedStep {
    float& step_;
    const float previous_;
public:
    FixedStep(float& step, float value) noexcept : step_(step), previous_(step) { step_ = value; }
    ~FixedStep() { step_ = previous_; }
    FixedStep(const FixedStep&) = delete;
    FixedStep& operator=(const FixedStep&) = delete;
};

DdrawScope privateDdrawScope() {
    // The launcher opts in only for a native Windows private desktop, not Wine.
    wchar_t enabled[2]{}, session[40]{}, desk[80]{}, modulePath[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"GOTHIC_TEST_PRIVATE_WINDOWS_DESKTOP", enabled, 2) != 1 || enabled[0] != L'1')
        return DdrawScope::Outside;
    wchar_t candidate[2]{};
    if (GetEnvironmentVariableW(L"GOTHIC_TEST_NATIVE_DDRAW_CANDIDATE", candidate, 2) != 1)
        return DdrawScope::Unknown;
    if (candidate[0] != L'1') return DdrawScope::Outside;
    const auto length = GetEnvironmentVariableW(L"GOTHIC_TEST_SESSION", session, 40);
    DWORD bytes{};
    const auto desktop = GetThreadDesktop(GetCurrentThreadId());
    if (length != 32 || !desktop || !GetUserObjectInformationW(desktop, UOI_NAME, desk, sizeof(desk), &bytes) ||
        std::wstring(desk) != std::wstring(L"GothicTest-") + session)
        return DdrawScope::Unknown;
    const auto ddraw = GetModuleHandleW(L"ddraw.dll");
    const auto pathLength = ddraw ? GetModuleFileNameW(ddraw, modulePath, MAX_PATH) : 0;
    if (!pathLength || pathLength >= MAX_PATH) return DdrawScope::Unknown;
    wchar_t system[MAX_PATH]{}, wow[MAX_PATH]{};
    const auto n = GetSystemDirectoryW(system, MAX_PATH);
    const auto w = GetSystemWow64DirectoryW(wow, MAX_PATH);
    const auto matches = [&](const wchar_t* dir) {
        return _wcsicmp(modulePath, (std::wstring(dir) + L"\\ddraw.dll").c_str()) == 0;
    };
    if ((n && n < MAX_PATH && matches(system)) || (w && w < MAX_PATH && matches(wow)))
        return DdrawScope::System;
    return DdrawScope::Unknown;
}

void silenceGame() {
    if (zsound) zsound->SetMasterVolume(0.0f);
    if (zmusic) zmusic->SetVolume(0.0f);
}

// An open console otherwise tries to detach its view after the screen is gone.
void hideConsole() {
    if (auto* console = zCConsole::cur_console; console && console->IsVisible())
        console->Hide();
}

struct TestViews {
    int previous = zoptions->ReadBool("GAME", "animatedWindows", 1);
    TestViews() { zoptions->WriteBool("GAME", "animatedWindows", 0, 1); }
    ~TestViews() {
        zoptions->WriteBool("GAME", "animatedWindows", previous, 1);
        if (ogame) ogame->UpdateViewSettings();
        oCInformationManager::GetInformationManager().UpdateViewSettings();
    }
};
}

Session::Session(CGameManager& manager, Channel& channel) : manager_(manager), channel_(channel) {}
Session::~Session() {
    if (physicalMouse_.requested() && zinput) zinput->SetDeviceEnabled(zINPUT_MOUSE, 0);
}

bool Session::updateMouse(const std::string& op) {
    if (!mouseAllowed_ || !zinput) throw std::runtime_error("Physical mouse not available");
    const bool allowed = hWndApp && GetForegroundWindow() == hWndApp &&
        IsWindowVisible(hWndApp) && !IsIconic(hWndApp) && loaded_ && ogame && player &&
        !ogame->inLoadSaveGame && !manager_.exitGame && !status_ && held_.empty() &&
        zinput->GetDeviceConnected(zINPUT_MOUSE);
    auto set = [](bool on) { zinput->SetDeviceEnabled(zINPUT_MOUSE, on ? 1 : 0); };
    auto enabled = [] { return zinput->GetDeviceEnabled(zINPUT_MOUSE) != 0; };
    if (op == "status") return physicalMouse_.poll(allowed, set, enabled);
    if (op != "on" && op != "off") throw std::invalid_argument("Expected physicalmouse on|off|status");
    return physicalMouse_.change(op == "on", allowed, set, enabled);
}

bool Session::serve() {
    TestViews views;
    struct MenuCleanup {
        Session& session;
        ~MenuCleanup() {
            hideConsole();
            session.closeMenus();
        }
    } cleanup{*this};
    char multiplier[2]{};
    if (GetEnvironmentVariableA("GOTHIC_TEST_SPEED", multiplier, 2) == 1)
        timeMultiplier_ = timeMultiplier(multiplier[0]);
    char headed[2]{};
    visible_ = GetEnvironmentVariableA("GOTHIC_TEST_HEADED", headed, 2) == 1 && headed[0] == '1';
    char audio[2]{};
    soundEnabled_ = visible_ || (GetEnvironmentVariableA("GOTHIC_TEST_HEADLESS_AUDIO", audio, 2) == 1 && audio[0] == '1');
    if (!soundEnabled_) silenceGame();
    if (zinput) zinput->SetDeviceEnabled(zINPUT_MOUSE, 0);
    if (visible_ && hWndApp) {
        // Keep the game next to Studio without stealing focus on each step.
        SetWindowPos(hWndApp, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetWindowPos(hWndApp, HWND_TOP, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    char captureSetting[2]{};
    capture_ = GetEnvironmentVariableA("GOTHIC_TEST_CAPTURE", captureSetting, 2) != 1 || captureSetting[0] != '0';
    char dx11[2]{};
    dx11_ = GetEnvironmentVariableA("GOTHIC_TEST_DX11", dx11, 2) == 1 && dx11[0] == '1';
    if (capture_ || dx11_) initDxCapture();
    char clock[2]{};
    externalClock_ = GetEnvironmentVariableA("GOTHIC_TEST_LIVE", clock, 2) == 1 && clock[0] == '1';
    char mouse[2]{};
    mouseAllowed_ = externalClock_ && visible_ && zinput &&
        GetEnvironmentVariableA("GOTHIC_TEST_PHYSICAL_MOUSE", mouse, 2) == 1 && mouse[0] == '1';
    char observation[2]{};
    npcFrames_ = !externalClock_ && GetEnvironmentVariableA("GOTHIC_TEST_NPC_FRAME", observation, 2) == 1 &&
        observation[0] == '1' && LiveWorld::enableGeneration();
    fixtureAllowed_ = testFixtureSession() && LiveWorld::enableGeneration();
    const bool liveGeneration = externalClock_ && LiveWorld::enableGeneration();
    channel_.send({"{\"protocol\":1,\"bridgeVersion\":\"" GT_BRIDGE_VERSION "\",\"appearance\":1,\"pid\":" + std::to_string(GetCurrentProcessId()) +
        ",\"window\":" + std::to_string(reinterpret_cast<std::uintptr_t>(hWndApp)) +
        ",\"navigationCards\":true,\"saveSlots\":true,\"debugOverlay\":true" +
        (externalClock_ && capture_ ? ",\"liveShot\":true" : "") +
        (npcFrames_ ? ",\"npcFrame\":1" : "") +
        (mouseAllowed_ ? ",\"physicalMouse\":true" : "") +
        (liveGeneration && testMouseSession() ? ",\"virtualPointer\":1" : "") +
        (fixtureAllowed_ ? ",\"testFixture\":1" : "") +
        (liveGeneration ? ",\"dialogReceipts\":true,\"localGeometry\":true,\"mobInteraction\":true,\"documentModal\":true,\"lootSource\":1,\"worldView\":1,\"publicModal\":1" : "") +
        ",\"live\":true,\"gameActions\":true,\"perception\":true,\"maneuvers\":true,\"passages\":true,\"combatEvents\":true,\"attackIds\":true,\"localWaypoints\":true,\"dialogHistory\":true,\"liveJournal\":true,\"liveInventoryCursor\":true,\"combatCursor\":true,\"playerActions\":true,\"commandCards\":true,\"multiProcess\":" + (GetModuleHandleW(L"MultiProcess.asi") ? "true}" : "false}")});
    std::string line;
    while (!manager_.exitGame && (deferred_ || channel_.receive(line, externalClock_))) {
        Reply reply;
        try {
            const auto command = deferred_ ? std::move(*deferred_) : parse(line);
            deferred_.reset();
            if (command.action == Action::Quit) {
                // This session bypasses the menu's normal "Quit" command.
                zoptions->WriteBool("INTERNAL", "gameAbnormalExit", 0, 0);
                zoptions->Save("Gothic.ini");
                traceShutdown();
                channel_.send({"true"});
                return false;
            }
            if (command.action == Action::Play) {
                if (physicalMouse_.requested()) updateMouse("off");
                if (!visible_ || !loaded_ || !ogame || !player)
                    throw std::runtime_error("Play requires a loaded game window");
                held_.clear();
                if (pausedMenu_) closeMenus();
                if (!SetEnvironmentVariableA("GOTHIC_TEST_SESSION", nullptr))
                    throw std::runtime_error("Could not release game session");
                manager_.gameIdle = manager_.dontStartGame = 0;
#ifndef GOTHICTEST_G1
                manager_.exitSession = 0;
#endif
                if (ogame->IsOnPause()) ogame->Unpause();
                if (zinput) {
                    zinput->ClearKeyBuffer();
                    zinput->SetDeviceEnabled(zINPUT_MOUSE, 1);
                }
                channel_.send({"true"});
                return true;
            }
            reply = run(command);
            if (deferred_) continue;
        } catch (const std::exception& e) {
            reply.json = "{\"error\":" + quote(e.what()) + "}";
        }
        channel_.send(reply);
    }
    return false;
}

void Session::advance(int count) {
    beforePause_.reset();
    // Pace the rendered frames, never the loading screen or a paused debugger.
    // Start a new clock per command so Next cannot cause a catch-up burst.
    const bool live = visible_ && loaded_;
    std::optional<FixedStep> time;
    float frameSeconds = 0.0f;
    auto deadline = std::chrono::steady_clock::now();
    auto* const recording = loaded_ ? video_.get() : nullptr;
    const bool audio = recording && recording->hasAudio();
    const int fps = recording ? recording->clock.fps : 40;
    const int renders = recording ? recording->clock.renders(count) : count;
    if (loaded_ && ogame) {
        float seconds = (skippingSpeech() ? 1.6f : 1.f) / fps;
        if (externalClock_ && !recording) {
            if (lastLiveFrame_ != std::chrono::steady_clock::time_point{})
                seconds = liveFrameSeconds(std::chrono::duration<float>(deadline - lastLiveFrame_).count());
            lastLiveFrame_ = deadline;
        }
        time.emplace(ogame->timeStep, seconds);
        frameSeconds = seconds;
    }
    for (int i = 0; i < renders; ++i) {
        if (live && !PointerSource::current && !pumpMessages()) manager_.exitGame = 1;
        if (physicalMouse_.requested()) updateMouse("status");
        if (!ogame || !player || !ogame->GetGameWorld() || manager_.exitGame)
            throw std::runtime_error("Session lost");
        if (!status_ && loaded_ && ogame->IsOnPause()) {
            if (PointerSource::current) throw std::runtime_error("Virtual mouse world paused");
            ogame->Unpause();
        }
        if (!status_ && skippingSpeech()) alignDialogueTurn();
        auto* liveEvents = externalClock_ && loaded_ && !status_ ? &liveWorld_.events : nullptr;
        if (liveEvents) liveWorld_.bind();
        LiveEvents::Scope captureEvents(liveEvents, frame_ + i + 1);
        LiveHits::Scope hits(externalClock_ && loaded_ && !status_ ? &liveWorld_ : nullptr, frame_ + i + 1);
        if (liveEvents) mobInputTrace().beginFrame();
        renderFrame(capture_ && i == renders - 1, recording, [this, liveEvents, i] {
            auto cards = cards_.views();
            if (status_) status_->Render();
            else {
                PublicModal::Render modal(publicModal_, liveEvents ? LiveWorld::generation() : 0, frame_ + i + 1, pendingModalBack_);
                PublicFixture::Render fixture(pendingFixture_);
                view_.render();
                alpha_ = readAlphaStats();
                ogame->RenderBlit();
            }
            KeyHold::endFrame();
        });
        if (liveEvents) mobInputTrace().finishFrame(frameSeconds);
        if (externalClock_ && loaded_) liveWorld_.frame(frame_ + i + 1);
        // Audio capture paces the renderer from the game's real-time mix.
        if (live && !externalClock_ && !audio) {
            deadline += frameInterval(timeMultiplier_, fps);
            std::this_thread::sleep_until(deadline);
        }
    }
    frame_ += count;
}

void Session::closeWorldPanels() {
    if (!loaded_) return;
    auto* const game = ogame;
    auto* const hero = player;
    auto* const world = game ? game->GetGameWorld() : nullptr;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    bool extended = false;
    auto read = [&] {
        if (!world || !hero || ogame != game || player != hero || game->GetGameWorld() != world ||
            game->inLoadSaveGame || manager_.exitGame || std::chrono::steady_clock::now() >= deadline)
            throw std::runtime_error("World changed or timed out while closing panels");
        checkDialoguePartner();
        if (trading()) return WorldPanel::Trade;
        if (inDialogue()) {
            const auto& d = oCInformationManager::GetInformationManager();
            if (d.IsWaitingForEnd && d.IsWaitingForScript) {
                if (!extended) {
                    deadline += std::chrono::seconds(15);
                    extended = true;
                }
                return WorldPanel::EndingScript;
            }
            return WorldPanel::Dialogue;
        }
        if (hero->inventory2.IsOpen()) return WorldPanel::Inventory;
        if (openCorpsePane() || (oCNpc::stealcontainer && oCNpc::stealcontainer->IsOpen()))
            return WorldPanel::Closing;
        return WorldPanel::None;
    };
    auto close = [&](WorldPanel panel) {
        if (!menus_.empty() || status_ || zCMenu::GetActive() || game->IsOnPause())
            throw std::runtime_error("Close the active menu before changing world");
        if (panel == WorldPanel::Trade) {
            trade({Action::TradeClose});
        } else if (panel == WorldPanel::Dialogue) {
            oCInformationManager::GetInformationManager().Exit();
        } else if (panel == WorldPanel::Inventory) {
            KeyHold key(gameplayKeys("ACTION_INVENTORY"));
            key.dispatch();
        }
    };
    settleWorldPanels(read, close, [&] { advance(1); });
}

void Session::load(int slot) {
    const bool fresh = slot == 0;
    int playTime = 0;
    if (!fresh) {
        auto* entry = slotInfo(manager_, slot);
        if (!entry->DoesSavegameExist()) throw std::invalid_argument("Empty save slot");
        playTime = entry->m_PlayTimeSeconds;
    }
    hideConsole();
    held_.clear();
    closeWorldPanels();
    beforePause_.reset();
    if (externalClock_ || npcFrames_ || fixtureAllowed_) LiveWorld::invalidate();
    loaded_ = false;
    view_ = {};
    alpha_ = {};
    if (menus_.empty()) {
        manager_.gameSession->SetShowPlayerStatus(0);
        manager_.PreMenu();
    } else closeMenus();
    if (fresh) {
        if (!zgameoptions) throw std::runtime_error("No game profile loaded");
#ifdef GOTHICTEST_G1
        constexpr auto worldKey = "world";
#else
        // Match Gothic II's NEW_GAME menu. A lowercase key can load a different world in tests.
        constexpr auto worldKey = "World";
#endif
        auto world = zgameoptions->ReadString("SETTINGS", worldKey, "");
        if (!world.Length()) throw std::runtime_error(std::string("Missing [SETTINGS] ") + worldKey + " in game profile");
        manager_.GameSessionReset();
        manager_.gameSession->LoadGame(-2, world);
    } else {
        // LeGo scripts find their part of the save through the slot selected in the load menu.
        if (manager_.menu_load_savegame) manager_.menu_load_savegame->m_selSlot = slot;
        manager_.Read_Savegame(slot);
    }
    if (!player || !ogame || !ogame->GetGameWorld()) throw std::runtime_error("Load failed");
    manager_.introActive = 0;
    manager_.PostMenu(zSTRING(fresh ? "NEW_GAME" : "SAVEGAME_LOAD"));
    // The test loop skips the main loop's initial playtime tick.
    manager_.GetPlaytimeSeconds();
    manager_.playTime = playTime;
    ogame->UpdateViewSettings();
    oCInformationManager::GetInformationManager().UpdateViewSettings();
    // We replace the main menu loop. Its startup view otherwise stays on
    // top of the 3D scene, even after the world is ready and the HUD updates.
    if (manager_.initScreen) manager_.InitScreen_Close();
    if (!soundEnabled_) silenceGame();
    ogame->SetShowPlayerStatus(1);
    if (ogame->IsOnPause()) ogame->Unpause();
    frame_ = 0;
    liveWorld_.reset();
    publicModal_ = {};
    // Let views that pause the game while preparing their data finish and
    // redraw before exposing the first screenshot to the runner.
    int readyFrames = 0;
    // Gothic II waits 2.5 seconds here. A fast computer renders thousands of frames meanwhile.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    do {
        advance(1);
        if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("World entry timed out");
        bool loading = ogame->inLoadSaveGame || ogame->IsOnPause();
#ifndef GOTHICTEST_G1
        loading |= ogame->m_bWorldEntered != 0;
#endif
        if (loading)
            readyFrames = 0;
        else
            ++readyFrames;
    } while (readyFrames < 3);
    lastLiveFrame_ = {};
    loaded_ = true;
}

Reply Session::save(int slot, bool overwrite) {
    if (status_ || !menus_.empty() || (zCConsole::cur_console && zCConsole::cur_console->IsVisible()) ||
        inDialogue() || trading() || player->inventory2.IsOpen() || player->IsDead() ||
        player->IsUnconscious() || ogame->inLoadSaveGame || ogame->IsOnPause())
        throw std::runtime_error("Save requires a living hero outside menus and dialogue");

    if (documentSaveBlocked(observeDocument()))
        throw std::runtime_error("Close the document before saving");
    static_assert(BS_MAX == 31 && BS_SIT == 11 && BS_LIE == 12 && BS_MOBINTERACT == 15 && BS_MOBINTERACT_INTERRUPT == 16);
    if (mobSaveBlocked(player->GetInteractMob() != nullptr, player->GetBodyState()))
        throw std::runtime_error("Save requires the hero to finish MOB interaction");
    const auto metadata = writeSlot(manager_, slot, overwrite);
    auto result = modalState();
    result.json.pop_back();
    result.json += ",\"savedSlot\":" + metadata + "}";
    return result;
}

bool Session::scopedModalBackAllowed() const {
    DWORD pid = 0;
    return externalClock_ && testMouseSession() && hWndApp && IsWindow(hWndApp) && !IsIconic(hWndApp) &&
        GetWindowThreadProcessId(hWndApp, &pid) && pid == GetCurrentProcessId() && loaded_ && ogame && player &&
        !status_ && menus_.empty() && !journal_ && held_.empty() && !physicalMouse_.requested() &&
        !pendingFixture_ && !pendingModalBack_ && !video_ && !inDialogue() && !trading() &&
        !player->inventory2.IsOpen() && !player->IsDead() && !player->IsUnconscious() &&
        !ogame->inLoadSaveGame && !ogame->IsOnPause() && !observeDocument().open &&
        !zCMenu::GetActive() && !(zCConsole::cur_console && zCConsole::cur_console->IsVisible());
}

Reply Session::testFixture(const Command& command) {
    if (!fixtureAllowed_ || !validFixtureName(command.name))
        throw std::runtime_error("Test fixture requires an explicitly opted-in bridge session");
    if (status_ || !menus_.empty() || journal_ || !held_.empty() || physicalMouse_.requested() ||
        video_ || pendingFixture_ || inDialogue() || trading() || player->inventory2.IsOpen() ||
        player->IsDead() || player->IsUnconscious() || player->IsMovLock() ||
        ogame->inLoadSaveGame || ogame->IsOnPause() || observeDocument().open ||
        (zCConsole::cur_console && zCConsole::cur_console->IsVisible()) ||
        publicModal_.current(LiveWorld::generation(), frame_))
        throw std::runtime_error("Test fixture requires idle gameplay");
    const auto generation = LiveWorld::generation();
    auto* const world = ogame->GetGameWorld();
    auto* const hero = player;
    if (!generation || !world) throw std::runtime_error("Fixture generation unavailable");
    PublicFixture fixture(command.name);
    struct Clear { PublicFixture*& target; ~Clear() { target = nullptr; } } clear{pendingFixture_};
    pendingFixture_ = &fixture;
    advance(1);
    if (!ogame || ogame->GetGameWorld() != world || player != hero ||
        LiveWorld::generation() != generation)
        throw std::runtime_error("Fixture changed world or generation; outcome unconfirmed");
    return {std::string("{\"schema\":1,\"fixture\":") + quote(command.name) +
        ",\"status\":" + quote(fixture.status()) + ",\"generation\":" + std::to_string(generation) +
        ",\"frame\":" + std::to_string(frame_) + ",\"proof\":false}"};
}

Reply Session::run(const Command& command) {
    if (command.action == Action::SaveSlots) return listSlots(manager_);
    if (command.action == Action::Live && command.name == "physicalmouse" && command.keys.size() == 1) {
        const bool active = updateMouse(command.keys.front());
        return {std::string("{\"physicalMouseActive\":") + (active ? "true}" : "false}")};
    }
    if (physicalMouse_.requested()) {
        if (command.action == Action::ReleaseKeys || command.action == Action::Load || command.action == Action::NewGame)
            updateMouse("off");
        else if (command.action == Action::Key || command.action == Action::KeyDown || command.action == Action::KeyUp ||
                 command.action == Action::MouseMove || command.action == Action::MouseWheel)
            throw std::runtime_error("Release physical mouse before synthetic input");
    }
    if (command.action == Action::VirtualMouse) return virtualMouse(command);
    if (command.action == Action::StartVideo) {
        if (video_) throw std::runtime_error("Video recording already active");
        if (command.audio && !soundEnabled_) throw std::runtime_error("Game audio requires --headed or --headless-audio");
        if (command.video && !capture_) initDxCapture();
        video_ = std::make_unique<VideoRecorder>(command.name, command.number, command.audio, command.video);
        return {"true"};
    }
    if (command.action == Action::StopVideo) {
        if (!video_) throw std::runtime_error("No active video recording");
        auto recording = std::move(video_);
        return {recording->finish()};
    }
    if (command.action == Action::Menu) {
        if (!held_.empty()) throw std::runtime_error("Release held input before opening a menu");
        return menu(command);
    }
    if (pausedMenu_ && command.action != Action::Shot)
        throw std::runtime_error("Press ESC to resume gameplay first");
    if (command.action == Action::NewGame || command.action == Action::Load) {
        loading_.reset();
        if (command.recordLoading && !video_)
            throw std::runtime_error("Call game.startVideo() before recording a load");
        if (!command.loadingTargets.empty() && !capture_)
            throw std::runtime_error("Screenshots disabled for this run");
        std::unique_ptr<LoadingCapture> pending;
        if (command.recordLoading || !command.loadingTargets.empty())
            pending = std::make_unique<LoadingCapture>(command.loadingTargets,
                command.recordLoading ? video_.get() : nullptr);
        load(command.number);
        if (pending) {
            auto result = pending->finish(modalState());
            loading_ = std::move(pending);
            return result;
        }
    }
    if ((command.action != Action::Shot || menus_.empty()) &&
        (!loaded_ || !ogame || !player || !ogame->GetGameWorld()))
        throw std::runtime_error("Call game.load(slot) or game.newGame() first");
    switch (command.action) {
    case Action::TestFixture: return testFixture(command);
    case Action::Overlay:
        cards_.update(command.label);
        return {"true"};
    case Action::NpcFrame:
        if (!npcFrames_ || externalClock_) throw std::runtime_error("Classic test observation required");
        return liveWorld_.npcFrame(command, frame_);
    case Action::State:
        if (externalClock_ || npcFrames_) return modalState();
        return inspect(command, frame_, alpha_, status_ != nullptr);
    case Action::CommandCard:
        if (!externalClock_) throw std::runtime_error("Live session required");
        cards_.push(command.name);
        return {"true"};
    case Action::Live:
        if (!externalClock_) throw std::runtime_error("Live session required");
        if (command.name == "document" && command.keys.empty()) return documentState();
        if (command.name == "modalback") {
            if (command.keys.size() != 2) throw std::invalid_argument("Expected modalback generation tick");
            const unsigned generation = liveNumber(command.keys[0], 1, 2147483647);
            const int tick = liveNumber(command.keys[1], 0, 2147483646);
            PublicModal::Back back;
            if (generation != LiveWorld::generation() || tick != frame_ || !scopedModalBackAllowed() ||
                !publicModal_.armBack(back, generation, tick))
                throw std::runtime_error("Scoped modal Back unavailable or stale");
            auto* const world = ogame->GetGameWorld();
            auto* const hero = player;
            {
                struct Clear { PublicModal::Back*& target; ~Clear() { target = nullptr; } } clear{pendingModalBack_};
                pendingModalBack_ = &back;
                advance(1);
            }
            if (!back.consumed || generation != LiveWorld::generation() || frame_ != tick + 1 ||
                !ogame || ogame->GetGameWorld() != world || player != hero)
                throw std::runtime_error("Scoped modal Back not consumed or state changed; observe current state");
            auto reply = modalState();
            reply.json.pop_back();
            reply.json += ",\"modalBack\":{\"consumed\":true,\"proof\":false,\"stateGeneration\":" +
                std::to_string(generation) + ",\"fromTick\":" + std::to_string(tick) +
                ",\"tick\":" + std::to_string(frame_) + "}}";
            return reply;
        }
        if (command.name == "documentclose") {
            if (command.keys.size() != 3) throw std::invalid_argument("Expected documentclose revision generation tick");
            const unsigned revision = liveNumber(command.keys[0], 1, 2147483647);
            const unsigned generation = liveNumber(command.keys[1], 1, 2147483647);
            const int tick = liveNumber(command.keys[2], 0, 2147483647);
            if (generation != LiveWorld::generation() || tick != frame_ || status_ || !menus_.empty() || zCMenu::activeList.GetNumInList() > 0 ||
                !held_.empty() || physicalMouse_.requested() || inDialogue() || trading() ||
                player->inventory2.IsOpen() || player->IsDead() || player->IsUnconscious() ||
                (zCConsole::cur_console && zCConsole::cur_console->IsVisible()) ||
                ogame->inLoadSaveGame || ogame->IsOnPause() ||
                !documentRevision_.accepts(observeDocument(), generation, revision, tick, frame_))
                throw std::runtime_error("Document changed, not topmost, or another input owns the game");
            Command enter{Action::Key};
            enter.number = 1;
            enter.keys = {"ENTER"};
            dispatchKeys(enter); // Existing ordinary callback chain, never direct Close/SetMovLock.
            return modalState();
        }
        if (command.name == "checkpoint") {
            if (command.keys.size() != 1 && (command.keys.size() != 2 || command.keys[1] != "overwrite"))
                throw std::invalid_argument("Expected checkpoint slot [overwrite]");
            const int slot = liveNumber(command.keys[0], 1, 20);
            return save(slot, command.keys.size() == 2);
        }
        return liveWorld_.run(command, frame_);
    case Action::Face:
        if (distanceTo(command) > 1.f) faceTarget(command);
        return {"true"};
    case Action::ReleaseKeys:
        held_.clear();
        return {"true"};
    case Action::Save: return save(command.number, command.name == "overwrite");
    case Action::LoadingShot:
    case Action::Shot: {
        if (!capture_) throw std::runtime_error("Screenshots disabled for this run");
        if (command.action == Action::LoadingShot && !loading_)
            throw std::runtime_error("Loading screenshot unavailable");
        auto frame = command.action == Action::LoadingShot ? loading_->take(command.number)
            : beforePause_ && !pausedMenu_ ? *beforePause_ : capture();
        const bool currentWorld = command.action == Action::Shot && !beforePause_ && loaded_ &&
            menus_.empty() && !journal_ && !status_ && !pausedMenu_ && view_.drawn && ogame && player &&
            !ogame->inLoadSaveGame && !ogame->IsOnPause() && !player->IsInGlobalCutscene() &&
            !player->inventory2.IsOpen() && !inDialogue();
        const auto evidence = assessCapture(privateDdrawScope(), currentWorld, frame);
        const char* assessment = evidence == CaptureAssessment::Problematic
            ? ",\"captureAssessment\":\"problematic-ddraw-world\""
            : evidence == CaptureAssessment::Unknown ? ",\"captureAssessment\":\"unknown-ddraw\"" : "";
        return {"{\"width\":" + std::to_string(frame.width) + ",\"height\":" +
                std::to_string(frame.height) + assessment + "}", std::move(frame.pixels)};
    }
    case Action::Place:
    case Action::Goto: {
        if (inDialogue()) throw std::runtime_error("Finish the conversation before moving");
        const FixedStep time(ogame->timeStep, 0.025f);
        if (command.action == Action::Place) place(command);
        else goToWaypoint(command.name);
        advance(command.action == Action::Goto ? command.number : 20);
        break;
    }
    case Action::Give: giveItem(command.name, command.number); break;
    case Action::HitHero:
        if (player->IsDead()) throw std::runtime_error("Expected a living hero");
        hitHero(command);
        advance(1);
        break;
    case Action::WaitUntil:
    case Action::Equip:
    case Action::Take:
    case Action::Loot:
    case Action::UseItem:
    case Action::UseMob:
    case Action::SimulateHit:
    case Action::SimulateKill: {
        if (inDialogue() || player->inventory2.IsOpen() || player->IsDead())
            throw std::runtime_error("Expected a living hero outside dialogue and inventory");
        if (command.action == Action::WaitUntil) waitUntil(command.number);
        else if (command.action == Action::Equip) equipItem(command.name);
        else if (command.action == Action::Take) takeItem(command.name);
        else if (command.action == Action::Loot) lootItem(command.name);
        else if (command.action == Action::UseItem) useItem(command.name);
        else if (command.action == Action::UseMob) useMob(command.name);
        else simulateHit(command.name, command.action == Action::SimulateKill);
        advance(command.action == Action::WaitUntil ? 20 : 5);
        break;
    }
    case Action::Distance: return {std::to_string(distanceTo(command))};
    case Action::Knows: return {knows(command.name) ? "true" : "false"};
    case Action::Offers: return {offers(command.name) ? "true" : "false"};
    case Action::TradeStock: return inspectTrade();
    case Action::TradeBuy:
    case Action::TradeSell:
    case Action::TradeOffer:
    case Action::TradeRequest:
    case Action::TradeAccept:
    case Action::TradeReset:
    case Action::TradeClose:
        trade(command);
        advance(4);
        break;
    case Action::Talk: talk(command.name); advance(3); break;
    case Action::Choose: choose(command.name); advance(3); break;
    case Action::SkipLine: {
        // A short gap between output units is normal. Stop at most one unit.
        bool stopped = false;
        auto* const partner = oCInformationManager::GetInformationManager().Npc;
        for (int i = 0; i < 8 && inDialogue() && !selecting() && !trading(); ++i) {
            if (partner && oCInformationManager::GetInformationManager().Npc != partner) break;
            checkDialoguePartner();
            stopped = liveWorld_.skipLine();
            advance(1);
            if (stopped) break;
        }
        auto state = modalState();
        return {std::string(R"({"skipped":)") + (stopped ? "true" : "false") +
            R"(,"state":)" + state.json + "}"};
    }
    case Action::Skip: {
        SkipScope skip(timeMultiplier_);
        skipSpeech();
        advance(8);
        break;
    }
    case Action::Walk: {
        if (inDialogue()) throw std::runtime_error("Finish the conversation before moving");
        const FixedStep time(ogame->timeStep, 0.025f);
        if (distanceTo(command) <= command.number) break;
        faceTarget(command);
        {
            KeyHold key(gameplayKeys("ACTION_FORWARD"));
            key.dispatch();
            for (int i = 0; i < 90 && !inDialogue() && distanceTo(command) > command.number; ++i) {
                faceTarget(command);
                advance(5);
            }
        }
        advance(3);
        if (distanceTo(command) > command.number + 50)
            throw std::runtime_error("Movement interrupted, distance remaining: " + std::to_string(distanceTo(command)));
        break;
    }
    case Action::InventorySelected: return selectedInventoryItem();
    case Action::InventorySelect:
        selectInventoryItem(command.name);
        advance(1);
        break;
    case Action::MouseMove:
    case Action::MouseWheel: {
        // A single notch is visible to both event handlers and GetMousePos
        // readers. endFrame clears the delta even on multi-render video ticks.
        MouseMove move(command.x, command.z, command.number);
        if (command.action == Action::MouseWheel)
            zCInputCallback::DoEvents(command.number > 0 ? MOUSE_WHEELUP : MOUSE_WHEELDOWN);
        advance(1);
        break;
    }
    case Action::KeyDown:
    case Action::Key:
        dispatchKeys(command);
        if (deferred_) return {};
        break;
    case Action::KeyUp:
        if (!held_.erase(gameplayKeys(command.name).front().holdId()))
            throw std::invalid_argument("Input is not held");
        advance(1);
        break;
    case Action::WorldReady: {
        const bool ready = view_.drawn && !ogame->load_screen && !ogame->inLoadSaveGame &&
            !ogame->IsOnPause() && dxFrameComplete(dx11_);
        return {ready ? "true" : "false"};
    }
    case Action::Camera: view_.pose = command.pose; advance(1); break;
    case Action::ResetCamera: view_.pose.reset(); advance(1); break;
    case Action::Hud: view_.hideHud = command.name == "hide"; advance(1); break;
    case Action::Type: typeConsole(command.name); advance(1); break;
    case Action::Text: {
        const auto chars = decodeText(command.name);
        for (std::size_t i = 0; i < chars.size(); ++i) {
            unsigned point = chars[i];
            // Strict UTF-8 decoding guarantees complete UTF-16 pairs.
            if (point >= 0xd800 && point <= 0xdbff)
                point = 0x10000 + ((point - 0xd800) << 10) + (chars[++i] - 0xdc00);
            TextInput character(point);
            advance(1);
        }
        break;
    }
    case Action::Advance: advance(command.number); break;
    case Action::NewGame:
    case Action::Load: break;
    default: return inspect(command, frame_, alpha_, status_ != nullptr);
    }
    return modalState();
}

} // namespace gothicTest::GT_VARIANT

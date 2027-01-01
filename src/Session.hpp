#pragma once
#include "AlphaStats.hpp"
#include "Engine.hpp"
#include "CommandCards.hpp"
#include "DocumentModal.hpp"
#include "PublicModal.hpp"
#include "PublicFixture.hpp"
#include "Frame.hpp"
#include "Input.hpp"
#include "LiveWorld.hpp"
#include "JournalMenu.hpp"
#include "LoadingCapture.hpp"
#include "Protocol.hpp"
#include "Playback.hpp"
#include "PhysicalMouse.hpp"
#include "VideoRecorder.hpp"
#include "WorldView.hpp"
#include <memory>
#include <map>
#include <optional>
#include <vector>

namespace gothicTest { class Channel; }

namespace gothicTest::GT_VARIANT {

class Session {
public:
    Session(GT_API::CGameManager& manager, Channel& channel);
    ~Session();
    bool serve();
    static std::optional<int> runStatus(GT_API::zCMenu& menu);
private:
    Reply run(const Command& command);
    Reply virtualMouse(const Command& command);
    Reply testFixture(const Command& command);
    PublicFixture* pendingFixture_ = nullptr;
    bool fixtureAllowed_ = false;
    unsigned mouseSequence_ = 0;
    GT_API::CGameManager& manager_;
    Channel& channel_;
    std::optional<Command> deferred_;
    GT_API::zCMenu* status_ = nullptr;
    void dispatchKeys(const Command& command);
    void renderKeys(std::unique_ptr<KeyHold>& pulse, int frames);
    Reply modalState();
    Reply documentState();
    DocumentRevision documentRevision_;
    PublicModal publicModal_;
    PublicModal::Back* pendingModalBack_ = nullptr;
    bool scopedModalBackAllowed() const;
    void statusLoop(GT_API::zCMenu& menu, std::unique_ptr<KeyHold>& pulse, int frames);
    bool loaded_ = false;
    bool capture_ = true;
    bool visible_ = false;
    bool npcFrames_ = false;
    bool externalClock_ = false;
    bool mouseAllowed_ = false;
    PhysicalMouse physicalMouse_;
    bool updateMouse(const std::string& op);
    LiveWorld liveWorld_;
    CommandCards cards_;
    std::chrono::steady_clock::time_point lastLiveFrame_{};
    bool soundEnabled_ = false;
    int timeMultiplier_ = defaultTimeMultiplier;
    int frame_ = 0;
    AlphaStats alpha_;
    WorldView view_;
    WorldView titleView_;
    bool dx11_ = false;
    std::map<int, std::unique_ptr<KeyHold>> held_;
    std::unique_ptr<VideoRecorder> video_;
    std::unique_ptr<LoadingCapture> loading_;
    struct MenuEntry {
        GT_API::zCMenu* screen;
        int selection = -1;
    };
    std::vector<MenuEntry> menus_;
    std::unique_ptr<GT_API::oCLogScreen> journal_;
    JournalFocus journalFocus_ = JournalFocus::Tabs;
    std::optional<Frame> beforePause_;
    bool pausedMenu_ = false;
    int previousHud_ = 0;
    int previousMenuMode_ = 0;
    Reply menu(const Command& command);
    void leaveMenu(bool resumeParent = true);
    void closeMenus();
    void load(int slot);
    void closeWorldPanels();
    Reply save(int slot, bool overwrite);
    void advance(int count);
};

} // namespace gothicTest::GT_VARIANT

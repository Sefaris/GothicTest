#pragma once
#include "Engine.hpp"
#include "Frame.hpp"
#include "Protocol.hpp"
#include "Playback.hpp"
#include "VideoRecorder.hpp"
#include <optional>
#include <vector>

namespace gothicTest { class Channel; }

namespace gothicTest::GT_VARIANT {

class Session {
public:
    explicit Session(GT_API::CGameManager& manager) : manager_(manager) {}
    bool serve(Channel& channel);
private:
    Reply run(const Command& command);
    GT_API::CGameManager& manager_;
    bool loaded_ = false;
    bool capture_ = true;
    bool visible_ = false;
    int timeMultiplier_ = defaultTimeMultiplier;
    int frame_ = 0;
    std::unique_ptr<VideoRecorder> video_;
    struct MenuEntry {
        GT_API::zCMenu* screen;
        int selection = -1;
    };
    std::vector<MenuEntry> menus_;
    std::optional<Frame> beforePause_;
    bool pausedMenu_ = false;
    int previousHud_ = 0;
    int previousMenuMode_ = 0;
    Reply menu(const Command& command);
    void leaveMenu();
    void closeMenus();
    void load(int slot);
    void save(int slot);
    void advance(int count);
};

} // namespace gothicTest::GT_VARIANT

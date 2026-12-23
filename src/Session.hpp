#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"
#include "Playback.hpp"
#include "VideoRecorder.hpp"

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
    void load(int slot);
    void advance(int count);
};

} // namespace gothicTest::GT_VARIANT

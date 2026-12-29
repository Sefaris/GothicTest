#pragma once
#include "Protocol.hpp"
#include "Engine.hpp"
namespace gothicTest::GT_VARIANT {
class LiveInteraction {
    std::string previousChoices_;
    std::string previousNpc_;
    std::string lastChoice_ = "null";
    std::string lastPartner_;
    unsigned generation_ = 0;
    const void* lastUnit_ = nullptr;
    bool subtitleReady_ = false;
public:
    void clearHistory() { reset(); lastChoice_ = "null"; lastPartner_.clear(); }
    const std::string& lastChoice(const std::string& partner = {}) const {
        static const std::string none = "null";
        return partner.empty() || lastPartner_ == partner ? lastChoice_ : none;
    }
    void reset() {
        previousChoices_.clear();
        lastUnit_ = nullptr;
        subtitleReady_ = false;
    }
    void frame();
    Reply dialog(const std::string& npc, const std::string& choice = {}, unsigned requiredGeneration = 0);
    Reply skip();
};
Reply liveInventory(const Command& command);
}

#pragma once
#include "DialogueTape.hpp"
#include "Engine.hpp"
#include "Protocol.hpp"

namespace GT_API { class zCCSPlayer; class zCVob; }
namespace gothicTest::GT_VARIANT {
class LiveEvents {
    DialogueTape tape_;
    std::string partner_;
    unsigned conversation_ = 0;
    int tick_ = 0;
    void append(const std::string& type, const std::string& extra = {});
public:
    struct Scope {
        LiveEvents* previous;
        Scope(LiveEvents* active, int tick);
        ~Scope();
    };
    unsigned casts = 0;
    int lastSpell = -1;
    int castTick = -1;
    void cast(int spell) { ++casts; lastSpell = spell; castTick = tick_; }
    void reset();
    void sync(int tick);
    void line(GT_API::zCCSPlayer*, int, GT_API::zCVob*);
    void lost() { tape_.lost(); }
    unsigned cursor() const { return tape_.cursor(); }
    unsigned conversation() const { return partner_.empty() ? 0 : conversation_; }
    unsigned choice(int tick, const std::string& json, const std::string& receipt = {});
    Reply read(unsigned after, unsigned limit) const { return {tape_.read(after,limit)}; }
};
Reply lootView();
Reply spellView(const LiveEvents& events);
}

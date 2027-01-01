#pragma once
#include "Engine.hpp"
#include "AttackWindow.hpp"
#include "LiveInteraction.hpp"
#include "LiveHits.hpp"
#include "LiveEvents.hpp"
#include "LiveGeneration.hpp"
#include "Plunder.hpp"
#include "LiveStory.hpp"
#include "Protocol.hpp"
#include <unordered_map>

namespace GT_API { class zCVob; class zCWorld; }
namespace gothicTest::GT_VARIANT {

int liveNumber(const std::string& value, int min, int max);
class LiveWorld {
public:
    LiveEvents events;
    static bool enableGeneration();
    static void invalidate();
    static unsigned generation();
    void reset();
    void bind();
    void frame(int tick);
    bool skipLine() { return interaction_.skip(); }
    Reply npcFrame(const Command&, int frame);
    Reply run(const Command& command, int tick);
private:
    // These are comparison keys only. Never dereference a cached address.
    struct Identity { const void* node; int instance; unsigned serial; StrikeCursor strike; };
    unsigned attackSerial_ = 0, trackedSerial_ = 0;
    bool trackingNpc_ = false;
    StrikeCursor heroStrike_;
    std::unordered_map<const GT_API::zCVob*, Identity> known_;
    unsigned lastId_ = 0;
    GT_API::zCWorld* world_ = nullptr;
    std::string worldName_;
    unsigned boundGeneration_ = 0;
    DialogueGuard guard_;
    std::string context(int tick);
    friend struct LiveHits::Scope;
    LiveHits hits_;
    LiveInteraction interaction_;
    LiveJournal journal_;
    std::string id(GT_API::zCVob* vob);
    GT_API::zCVob* resolve(const std::string& name);
    void observeHits(int tick);
    LootPaneRevision lootPane_;
    Reply lootView(int tick, bool stamped);
    Reply observe(const Command&, int tick);
    Reply entity(const Command&, int tick);
    Reply passage(const Command&, int tick);
    Reply barrier(const std::string& id);
};
}

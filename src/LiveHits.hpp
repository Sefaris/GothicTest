#pragma once
#include "Engine.hpp"
#include <array>
#include <iosfwd>

namespace GT_API { class oCNpc; }
namespace gothicTest::GT_VARIANT {
class LiveWorld;

// Only the game thread reports damage. Never retain engine pointers in the log.
struct LiveHits {
    struct Event {
        unsigned serial;
        int tick;
        long long time;
        const char* kind;
        int source, target, before, after;
        unsigned attackId;
        int combo;
        bool dead, knockout;
        unsigned publicId = 0;
        bool sourceSeen = false, targetSeen = false;
    };
    std::array<Event, 256> recent{};
    unsigned publicSerial = 0;
    void reset() { recent = {}; }
    unsigned serial = 0;
    void write(std::ostream& out, int tick, bool fair = false, int after = -1) const;
    struct Scope {
        Scope(LiveWorld* world, int tick);
        ~Scope();
        unsigned contact(GT_API::oCNpc* source, GT_API::oCNpc* target) const;
        void record(const char* type, GT_API::oCNpc* source, GT_API::oCNpc* target, int hp, unsigned attackId) const;
        LiveWorld* world;
        int tick;
        Scope* previous;
    };
};
}

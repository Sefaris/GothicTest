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
    };
    std::array<Event, 48> recent{};
    unsigned serial = 0;
    void write(std::ostream& out, int tick) const;
    struct Scope {
        Scope(LiveWorld* world, int tick);
        ~Scope();
        void record(const char* type, GT_API::oCNpc* source, GT_API::oCNpc* target, int hp) const;
        LiveWorld* world;
        int tick;
        Scope* previous;
    };
};
}

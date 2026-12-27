#include "LiveHits.hpp"
#include "LiveWorld.hpp"
#include <chrono>
#include <ostream>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>

HOOKSPACE(LiveCombatHooks, GetGameVersion() == GT_VERSION);
namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
thread_local LiveHits::Scope* active = nullptr;

void __fastcall damage(oCNpc*, void*, oCNpc::oSDamageDescriptor&);
auto originalDamage = Union::CreateHook(reinterpret_cast<void*>(addresses.damage), &damage, Union::HookType::Hook_Detours);
void __fastcall damage(oCNpc* victim, void* edx, oCNpc::oSDamageDescriptor& hit) {
    auto* sample = active;
    if (!sample || !victim) return originalDamage(victim, edx, hit);
    auto* attacker = hit.pNpcAttacker;
    const int before = victim->attribute[NPC_ATR_HITPOINTS];
    const bool staggered = (victim->GetBodyState() & BS_MAX) == BS_STUMBLE;
    originalDamage(victim, edx, hit);
    sample->record(victim->attribute[NPC_ATR_HITPOINTS] < before ? "hit" : "contact", attacker, victim, before);
    if (!staggered && (victim->GetBodyState() & BS_MAX) == BS_STUMBLE)
        sample->record("stagger", attacker, victim, before);
}

void __fastcall parade(oCAniCtrl_Human*, void*, oCNpc*);
auto originalParade = Union::CreateHook(reinterpret_cast<void*>(addresses.parade), &parade, Union::HookType::Hook_Detours);
void __fastcall parade(oCAniCtrl_Human* controller, void* edx, oCNpc* other) {
    if (active && controller && controller->npc && other) {
        auto* self = controller->npc;
        const bool selfGuards = (self->GetBodyState() & BS_MAX) == BS_PARADE;
        const bool otherGuards = (other->GetBodyState() & BS_MAX) == BS_PARADE;
        if (selfGuards != otherGuards) {
            auto* target = selfGuards ? self : other;
            active->record("parry", selfGuards ? other : self, target, target->attribute[NPC_ATR_HITPOINTS]);
        }
    }
    originalParade(controller, edx, other);
}
}

LiveHits::Scope::Scope(LiveWorld* w, int frame) : world(w), tick(frame), previous(active) {
    active = w ? this : nullptr;
}
LiveHits::Scope::~Scope() { active = previous; }

void LiveHits::Scope::record(const char* type, oCNpc* source, oCNpc* target, int hp) const {
    // IDs are assigned by perception, never by damage arriving from an unseen NPC.
    const auto actor = [&](oCNpc* npc) {
        if (npc && npc == player) return 0;
        const auto it = world->known_.find(npc);
        return it == world->known_.end() ? -1 : int(it->second.serial);
    };
    const int a = actor(source), b = actor(target);
    if (b < 0 || (a < 0 && b != 0)) return;
    auto& log = world->hits_;
    const auto time = std::chrono::system_clock::now().time_since_epoch();
    const unsigned id = ++log.serial;
    log.recent[(id - 1) % log.recent.size()] = {id, tick,
        std::chrono::duration_cast<std::chrono::milliseconds>(time).count(), type,
        a, b, hp, target->attribute[NPC_ATR_HITPOINTS]};
}

void LiveHits::write(std::ostream& out, int tick) const {
    const auto actor = [&](int id) {
        if (id < 0) out << "null";
        else if (!id) out << "\"hero\"";
        else out << "\"npc:" << id << '"';
    };
    out << ",\"events\":[";
    bool comma = false;
    for (unsigned i = serial > recent.size() ? serial - unsigned(recent.size()) : 0; i < serial; ++i) {
        const auto& e = recent[i % recent.size()];
        if (tick - e.tick > 240) continue;
        out << (comma ? "," : "") << "{\"id\":" << e.serial << ",\"tick\":" << e.tick
            << ",\"timestamp\":" << e.time << ",\"type\":\"" << e.kind << "\",\"source\":";
        actor(e.source);
        out << ",\"target\":";
        actor(e.target);
        out << ",\"hpBefore\":" << e.before << ",\"hpAfter\":" << e.after << ",\"evidence\":\"engine\"}";
        comma = true;
    }
    out << ']';
}
}
HOOKSPACE(Global, true);

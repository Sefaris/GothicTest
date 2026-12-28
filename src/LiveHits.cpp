#include "LiveHits.hpp"
#include "LiveCombat.hpp"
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
    const unsigned attackId = hit.pFXHit ? 0 : sample->contact(attacker, victim);
    const int before = victim->attribute[NPC_ATR_HITPOINTS];
    const bool staggered = (victim->GetBodyState() & BS_MAX) == BS_STUMBLE;
    originalDamage(victim, edx, hit);
    sample->record(victim->attribute[NPC_ATR_HITPOINTS] < before ? "hit" : "contact", attacker, victim, before, attackId);
    if (!staggered && (victim->GetBodyState() & BS_MAX) == BS_STUMBLE)
        sample->record("stagger", attacker, victim, before, attackId);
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
            auto* source = selfGuards ? other : self;
            active->record("parry", source, target, target->attribute[NPC_ATR_HITPOINTS],
                           active->contact(source, target));
        }
    }
    originalParade(controller, edx, other);
}
}

LiveHits::Scope::Scope(LiveWorld* w, int frame) : world(w), tick(frame), previous(active) {
    active = w ? this : nullptr;
}
LiveHits::Scope::~Scope() { active = previous; }

unsigned LiveHits::Scope::contact(oCNpc* source, oCNpc* target) const {
    if (!source || source == target) return 0;
    if (source == player) return attackContact(source, target, world->heroStrike_, world->attackSerial_, tick);
    const auto it = world->known_.find(source);
    if (it == world->known_.end() || it->second.node != source->globalVobTreeNode ||
        it->second.instance != source->GetInstance()) return 0;
    return attackContact(source, target, it->second.strike, world->attackSerial_, tick);
}

void LiveHits::Scope::record(const char* type, oCNpc* source, oCNpc* target, int hp, unsigned attackId) const {
    // IDs are assigned by perception, never by damage arriving from an unseen NPC.
    const auto actor = [&](oCNpc* npc) {
        if (npc && npc == player) return 0;
        const auto it = world->known_.find(npc);
        return it == world->known_.end() || it->second.node != npc->globalVobTreeNode ||
            it->second.instance != npc->GetInstance() ? -1 : int(it->second.serial);
    };
    const int a = actor(source), b = actor(target);
    if (b < 0 || (a < 0 && b != 0)) return;
    auto& log = world->hits_;
    const auto time = std::chrono::system_clock::now().time_since_epoch();
    int combo = -1;
    if (attackId) {
        if (source == player && world->heroStrike_.id == attackId) combo = world->heroStrike_.index;
        const auto src = world->known_.find(source);
        if (src != world->known_.end() && src->second.strike.id == attackId) combo = src->second.strike.index;
    }
    const unsigned id = ++log.serial;
    log.recent[(id - 1) % log.recent.size()] = {id, tick,
        std::chrono::duration_cast<std::chrono::milliseconds>(time).count(), type,
        a, b, hp, target->attribute[NPC_ATR_HITPOINTS], attackId, combo,
        bool(target->IsDead()), bool(target->IsUnconscious())};
}

void LiveHits::write(std::ostream& out, int tick, bool fair, int after) const {
    const auto actor = [&](int id) {
        if (id < 0) out << "null";
        else if (!id) out << "\"hero\"";
        else out << "\"npc:" << id << '"';
    };
    out << ",\"events\":[";
    const auto latest = fair ? publicSerial : serial;
    unsigned first = latest + 1;
    bool comma = false;
    for (unsigned i = serial > recent.size() ? serial - unsigned(recent.size()) : 0; i < serial; ++i) {
        const auto& e = recent[i % recent.size()];
        const auto eventId = fair ? e.publicId : e.serial;
        if (!eventId || (after < 0 && tick - e.tick > 240)) continue;
        if (first > eventId) first = eventId;
        if (after >= 0 && unsigned(after) >= eventId && unsigned(after) <= latest) continue;
        const bool sourceKnown = !fair || e.sourceSeen;
        out << (comma ? "," : "") << "{\"id\":" << eventId << ",\"tick\":" << e.tick
            << ",\"timestamp\":" << e.time << ",\"type\":\"" << e.kind << "\",\"source\":";
        actor(sourceKnown ? e.source : -1);
        out << ",\"target\":";
        actor(e.target);
        out << ",\"attackId\":" << (sourceKnown && e.attackId ? std::to_string(e.attackId) : "null")
            << ",\"comboIndex\":" << (sourceKnown && e.combo >= 0 ? std::to_string(e.combo) : "null")
            << ",\"dead\":" << (e.dead ? "true" : "false") << ",\"knockout\":" << (e.knockout ? "true" : "false")
            << ",\"hpBefore\":" << e.before << ",\"hpAfter\":" << e.after << ",\"evidence\":\"engine\"}";
        comma = true;
    }
    const bool gap = after >= 0 && (unsigned(after) < first - 1 || unsigned(after) > latest);
    out << "],\"cursor\":" << latest << ",\"gap\":" << (gap ? "true" : "false");
}
}
HOOKSPACE(Global, true);

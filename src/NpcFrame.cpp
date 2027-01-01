#include "LiveWorld.hpp"
#include "Inspect.hpp"
#include "Observation.hpp"
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

oCMobInter* currentMob(oCNpc* npc, oCMobInter* current) {
    auto* world = ogame->GetGameWorld();
    if (!world || !world->voblist) return nullptr;
    return confirmedMob(world->voblist->next, current, [&](zCVob* v) -> oCMobInter* {
        auto* candidate = v->CastTo<oCMobInter>();
        return candidate && candidate->GetHomeWorld() == world &&
            candidate->IsInteractingWith(npc) ? candidate : nullptr;
    });
}

Reply LiveWorld::npcFrame(const Command& command, int frame) {
    bind();
    const auto epoch = generation();
    if (!epoch || epoch != boundGeneration_ || ogame->inLoadSaveGame)
        throw std::runtime_error("NPC frame unavailable");
    auto* world = ogame->GetGameWorld();
    if (!world->voblist_npcs || !world->voblist || !parser)
        throw std::runtime_error("NPC frame unavailable");
    std::ostringstream out;
    out.precision(9);
    out << std::boolalpha << "{\"schema\":1,\"stateGeneration\":" << epoch
        << ",\"world\":" << text(world->worldName) << ",\"frame\":" << frame << ",\"npcs\":[";
    bool first = true;
    const auto base = parser->GetIndex(zSTRING("C_NPC"));
    for (const auto& name : command.keys) {
        const auto instance = parser->GetIndex(zSTRING(name.c_str()));
        auto* symbol = instance >= 0 ? parser->GetSymbol(instance) : nullptr;
        if (!symbol || symbol->type != zPAR_TYPE_INSTANCE || base < 0 || parser->GetBaseClass(instance) != base)
            throw std::invalid_argument("Expected NPC instance: " + name);
        for (auto* it = world->voblist_npcs->next; it; it = it->next) {
            auto* npc = it->data;
            if (!npc || npc->GetInstance() != instance) continue;
            const bool active = npc->GetHomeWorld() == world;
            const auto actor = !active ? std::string{} : npc == player ? std::string("hero") : id(npc);
            auto& ai = npc->state.curState;
            auto* current = active ? npc->GetInteractMob() : nullptr;
            auto* mob = currentMob(npc, current);
            const auto key = mob ? id(mob) : std::string{};
            if (!first) out << ',';
            first = false;
            out << "{\"instance\":" << quote(name) << ",\"instanceId\":" << instance
                << ",\"npcId\":" << npc->idx << ",\"runtimeId\":" << (actor.empty() ? "null" : quote(actor))
                << ",\"aiState\":" << (active && ai.valid && ai.name.Length() ? text(ai.name) : "null")
                << ",\"mobUse\":" << quote(!active ? "unknown" : !current ? "none" : key.empty() ? "unknown" : "using")
                << ",\"actualMob\":";
            if (key.empty()) out << "null";
            else {
                auto* visual = mob->GetVisual();
                auto vobName = mob->GetObjectName();
                auto visualName = visual ? visual->GetVisualName() : zSTRING();
                out << "{\"runtimeId\":" << quote(key)
                    << ",\"vobName\":" << (vobName.Length() ? text(vobName) : "null")
                    << ",\"visual\":" << (visualName.Length() ? text(visualName) : "null")
                    << ",\"occupied\":" << (mob->npcsCurrent > 0) << ",\"state\":" << mob->state
                    << ",\"targetState\":" << mob->state_target << '}';
            }
            out << ",\"character\":";
            writeStats(out, npc, true);
            out << '}';
        }
    }
    if (epoch != generation() || ogame->inLoadSaveGame || ogame->GetGameWorld() != world)
        throw std::runtime_error("NPC frame expired");
    out << "]}";
    return {out.str()};
}
}

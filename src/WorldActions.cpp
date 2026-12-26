#include "WorldActions.hpp"
#include <cmath>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
zCWaypoint& waypoint(const std::string& name) {
    auto net = ogame->GetGameWorld()->wayNet;
    auto wp = net ? net->GetWaypoint(zSTRING(name.c_str())) : nullptr;
    if (!wp) throw std::invalid_argument("Unknown waypoint: " + name);
    return *wp;
}

zVEC3 destination(const Command& command) {
    if (!command.name.empty()) return waypoint(command.name).GetPositionWorld();
    return zVEC3(float(command.x), player->GetPositionWorld().n[1], float(command.z));
}
}

void goToWaypoint(const std::string& name) {
    waypoint(name);
    player->BeamTo(zSTRING(name.c_str()));
    if (auto spawns = ogame->GetSpawnManager()) spawns->SpawnImmediately(1);
    if (auto camera = ogame->GetCameraAI()) camera->ReceiveMsg(zPLAYER_BEAMED);
}

void place(const Command& command) {
    const bool terrain = player->collDetectionStatic, objects = player->collDetectionDynamic;
    player->SetCollDetStat(false);
    player->SetCollDetDyn(false);
    player->SetPositionWorld(zVEC3(float(command.x), float(command.number), float(command.z)));
    if (auto ai = player->human_ai) {
        ai->fallDownDistanceY = 0;
        ai->fallDownStartY = float(command.number);
        ai->velocity = zVEC3(0, 0, 0);
        ai->velocityLen2 = 0;
    }
    player->SetCollDetStat(terrain);
    player->SetCollDetDyn(objects);
    if (auto spawns = ogame->GetSpawnManager()) spawns->SpawnImmediately(1);
    if (auto camera = ogame->GetCameraAI()) camera->ReceiveMsg(zPLAYER_BEAMED);
}

float distanceTo(const Command& command) {
    auto p = player->GetPositionWorld();
    auto dest = destination(command);
    return std::hypot(p.n[0] - dest.n[0], p.n[2] - dest.n[2]);
}

void faceTarget(const Command& command) {
    player->SetHeadingYWorld(destination(command));
}

int itemIndex(const std::string& name) {
    const int id = parser->GetIndex(zSTRING(name.c_str()));
    auto item = id >= 0 ? parser->GetSymbol(id) : nullptr;
    if (!item || item->type != zPAR_TYPE_INSTANCE || parser->GetBaseClass(id) != parser->GetIndex("C_ITEM"))
        throw std::invalid_argument("Unknown item: " + name);
    return id;
}

void giveItem(const std::string& name, int count) {
    player->CreateItems(itemIndex(name), count);
}

void equipItem(const std::string& name) {
    auto item = player->inventory2.IsIn(itemIndex(name), 1);
    if (!item) throw std::runtime_error("Item not in inventory: " + name);
    if (item->mainflag != ITM_CAT_NF && item->mainflag != ITM_CAT_FF && item->mainflag != ITM_CAT_ARMOR)
        throw std::runtime_error("Expected a melee weapon, ranged weapon or armor: " + name);
    if (item == player->GetEquippedMeleeWeapon() || item == player->GetEquippedRangedWeapon() ||
        item == player->GetEquippedArmor()) return;
    if (!player->CanUse(item)) throw std::runtime_error("Item requirements not met: " + name);
    player->EquipItem(item);
}

void waitUntil(int minutes) {
    int day, hour, minute;
    ogame->GetTime(day, hour, minute);
    const int current = hour * 60 + minute;
    if (current != minutes) ogame->SetTime(day + (minutes < current), minutes / 60, minutes % 60);
}

void takeItem(const std::string& name) {
    const int id = itemIndex(name);
    auto world = ogame->GetGameWorld();
    oCItem* target = nullptr;
    float nearest = 350.f;
    for (auto node = world->voblist_items->next; node; node = node->next) {
        auto item = node->data;
        if (!item || item->GetHomeWorld() != world || item->GetInstance() != id) continue;
        const float distance = player->GetDistanceToVob(*item);
        if (distance < nearest) {
            nearest = distance;
            target = item;
        }
    }
    if (!target) throw std::runtime_error("No loose item nearby: " + name);
    player->SetHeadingYWorld(target);
    player->DoTakeVob(target);
}

void lootItem(const std::string& name) {
    const int id = itemIndex(name);
    auto world = ogame->GetGameWorld();
    oCNpc* source = nullptr;
    float nearest = 600.f;
    for (auto node = world->voblist_npcs->next; node; node = node->next) {
        auto npc = node->data;
        if (!npc || npc == player || npc->GetHomeWorld() != world ||
            (!npc->IsDead() && !npc->IsUnconscious())) continue;
        const float distance = npc->GetDistanceToVob(*player);
        if (distance < nearest && npc->inventory2.IsIn(id, 1)) {
            nearest = distance;
            source = npc;
        }
    }
    if (!source) throw std::runtime_error("No fallen NPC with item nearby: " + name);
    auto item = source->RemoveFromInv(id, 1);
    if (!item) throw std::runtime_error("Could not remove loot: " + name);
    // Match the engine's inventory transfer. PutInInv takes the removed
    // item and may merge it into an existing stack.
    player->PutInInv(item);
}

void useItem(const std::string& name) {
    auto item = player->inventory2.IsIn(itemIndex(name), 1);
    if (!item || !player->CanUse(item)) throw std::runtime_error("No usable item: " + name);
    // Use the same messages as the inventory action key. UseItem alone
    // leaves most documents unread and never starts their animation.
    auto message = item->GetSchemeName().IsEmpty()
        ? new oCMsgManipulate(oCMsgManipulate::EV_EQUIPITEM, item)
        : new oCMsgManipulate(oCMsgManipulate::EV_USEITEMTOSTATE, item, player->interactItemCurrentState + 1);
    player->GetEM()->OnMessage(message, item);
}

void useMob(const std::string& scheme) {
    auto mob = player->FindMobInter(zSTRING(scheme.c_str()));
    if (!mob || player->GetDistanceToVob(*mob) > 400.f || !mob->CanInteractWith(player))
        throw std::runtime_error("No usable object nearby: " + scheme);
    player->SetHeadingYWorld(mob);
    mob->StartInteraction(player);
}

namespace {
oCNpc& nearbyNpc(const std::string& name, bool monsterOnly) {
    const int id = parser->GetIndex(zSTRING(name.c_str()));
    const auto* symbol = id >= 0 ? parser->GetSymbol(id) : nullptr;
    if (!symbol || symbol->type != zPAR_TYPE_INSTANCE || parser->GetBaseClass(id) != parser->GetIndex("C_NPC"))
        throw std::invalid_argument("Unknown NPC: " + name);
    oCNpc* target = nullptr;
    float nearest = 2000.f;
    for (auto node = ogame->GetGameWorld()->voblist_npcs->next; node; node = node->next) {
        auto npc = node->data;
        if (!npc || npc == player || npc->GetInstance() != id || npc->GetHomeWorld() != ogame->GetWorld()
            || npc->IsDead() || (monsterOnly && (!npc->IsMonster() || npc->IsHuman()))) continue;
        const float distance = npc->GetDistanceToVob(*player);
        if (distance < nearest) {
            nearest = distance;
            target = npc;
        }
    }
    if (!target) throw std::runtime_error((monsterOnly ? "No living monster nearby: " : "No living NPC nearby: ") + name);
    return *target;
}

unsigned long damageMask(DamageType type) {
    switch (type) {
    case DamageType::Barrier: return oEDamageType_Barrier;
    case DamageType::Blunt: return oEDamageType_Blunt;
    case DamageType::Edge: return oEDamageType_Edge;
    case DamageType::Fire: return oEDamageType_Fire;
    case DamageType::Fly: return oEDamageType_Fly;
    case DamageType::Magic: return oEDamageType_Magic;
    case DamageType::Point: return oEDamageType_Point;
    case DamageType::Fall: return oEDamageType_Fall;
    }
    throw std::invalid_argument("Unknown damage type");
}
}

void hitHero(const Command& command) {
    const auto mask = damageMask(command.damageType);
    auto* attacker = command.name.empty() ? nullptr : &nearbyNpc(command.name, false);
    player->OnDamage(attacker, attacker, static_cast<float>(command.number), mask, player->GetPositionWorld());
}

void simulateHit(const std::string& name, bool monsterOnly) {
    auto& target = nearbyNpc(name, monsterOnly);
    if (target.HasFlag(NPC_FLAG_IMMORTAL)) throw std::runtime_error("Target is immortal: " + name);
    // Let the engine and ZS_Dead handle death, experience and quest reactions.
    target.OnDamage(player, player, 10000.f, oEDamageType_Edge, target.GetPositionWorld());
    if (monsterOnly && !target.IsDead()) throw std::runtime_error("Monster survived simulated hit: " + name);
}

} // namespace gothicTest::GT_VARIANT

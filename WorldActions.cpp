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

static int itemIndex(const std::string& name) {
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
    if (item->mainflag != ITM_CAT_NF && item->mainflag != ITM_CAT_ARMOR)
        throw std::runtime_error("Expected a melee weapon or armor: " + name);
    if (item == player->GetEquippedMeleeWeapon() || item == player->GetEquippedArmor()) return;
    if (!player->CanUse(item)) throw std::runtime_error("Item requirements not met: " + name);
    player->EquipItem(item);
}

void waitUntil(int minutes) {
    int day, hour, minute;
    ogame->GetTime(day, hour, minute);
    const int current = hour * 60 + minute;
    if (current != minutes) ogame->SetTime(day + (minutes < current), minutes / 60, minutes % 60);
}

void simulateKill(const std::string& name) {
    const int id = parser->GetIndex(zSTRING(name.c_str()));
    if (id < 0) throw std::invalid_argument("Unknown monster: " + name);
    oCNpc* target = nullptr;
    float nearest = 2000.f;
    for (auto node = ogame->GetGameWorld()->voblist_npcs->next; node; node = node->next) {
        auto npc = node->data;
        if (!npc || npc == player || npc->GetInstance() != id || npc->GetHomeWorld() != ogame->GetWorld()
            || npc->IsDead() || !npc->IsMonster() || npc->IsHuman()) continue;
        const float distance = npc->GetDistanceToVob(*player);
        if (distance < nearest) {
            nearest = distance;
            target = npc;
        }
    }
    if (!target) throw std::runtime_error("No living monster nearby: " + name);
    // Let the engine and ZS_Dead handle death, experience and quest reactions.
    target->OnDamage(player, player, 10000.f, oEDamageType_Edge, target->GetPositionWorld());
    if (!target->IsDead()) throw std::runtime_error("Monster survived simulated hit: " + name);
}

} // namespace gothicTest::GT_VARIANT

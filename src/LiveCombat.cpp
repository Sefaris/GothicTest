#include "LiveCombat.hpp"
#include "Inspect.hpp"
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

void writeFighter(std::ostream& out, oCNpc* npc) {
    const auto body = npc->GetBodyState() & BS_MAX;
    auto* msg = npc->eventManager ? npc->eventManager->GetActiveMessage() : nullptr;
    auto* attack = msg ? msg->CastTo<oCMsgAttack>() : nullptr;
    const bool striking = body == BS_HIT || (attack &&
        (attack->subType <= oCMsgAttack::EV_ATTACKFINISH || attack->subType == oCMsgAttack::EV_SHOOTAT ||
         attack->subType == oCMsgAttack::EV_ATTACKBOW || attack->subType == oCMsgAttack::EV_ATTACKMAGIC));
    out << ",\"targetingHero\":" << (npc->enemy == player)
        << ",\"attacking\":" << striking << ",\"dead\":" << bool(npc->IsDead())
        << ",\"moving\":" << (body == BS_RUN || body == BS_WALK)
        << ",\"routine\":" << bool(npc->state.curState.isRtnState)
        << ",\"aiState\":" << text(npc->state.curState.name);
}

// Read the floor polygon at the proposed footstep. Ownership does not prove that
// the scripts would grant or refuse entry. Never run their permission checks.
void writeAccess(std::ostream& out, const zCPolygon* floor) {
    auto& tree = ogame->GetWorld()->bspTree;
    auto* manager = ogame->GetPortalRoomManager();
    if (!floor || !floor->flags.sectorPoly || !manager || floor->flags.sectorIndex >= tree.sectorList.GetNumInList()) {
        out << "null";
        return;
    }
    auto* sector = tree.sectorList[floor->flags.sectorIndex];
    if (!sector || !sector->sectorName.Length()) {
        out << "null";
        return;
    }
    const auto index = manager->GetPortalRoomIndex(sector->sectorName);
    auto* room = index >= 0 && index < manager->portals.GetNumInList() ? manager->portals[index] : nullptr;
    const bool owned = room && (room->ownerNpc.Length() || room->ownerGuild > 0);
    out << "{\"sector\":" << text(sector->sectorName)
        << ",\"owner\":" << (room && room->ownerNpc.Length() ? text(room->ownerNpc) : "null")
        << ",\"ownerGuild\":" << (room && room->ownerGuild > 0 ? std::to_string(room->ownerGuild) : "null")
        << ",\"private\":" << owned << ",\"entering\":" << (owned && room != manager->curPlayerRoom && (!player->groundPoly || !player->groundPoly->flags.sectorPoly || player->groundPoly->flags.sectorIndex != floor->flags.sectorIndex))
        << ",\"permission\":null}";
}

Reply rangedState(oCNpc* target, bool visible) {
    const auto mode = player->GetWeaponMode();
    auto* weapon = player->GetEquippedRangedWeapon();
    auto* left = player->GetLeftHand();
    auto* right = player->GetRightHand();
    auto* l = left ? left->CastTo<oCItem>() : nullptr;
    auto* r = right ? right->CastTo<oCItem>() : nullptr;
    if (l && (l->mainflag & ITM_CAT_FF)) weapon = l;
    if (r && (r->mainflag & ITM_CAT_FF)) weapon = r;
    const int ammo = weapon ? weapon->munition : -1;
    const bool inHand = ammo > 0 && ((l && l->GetInstance() == ammo) || (r && r->GetInstance() == ammo));
    auto* ani = player->GetAnictrl();
    auto* focus = oCNpcFocus::focus;
    const auto delta = player->GetPositionWorld() - target->GetPositionWorld();
    const float distance = std::hypot(delta.n[0], delta.n[1], delta.n[2]);
    bool projectile = false;
    auto& active = ogame->GetWorld()->activeVobList;
    for (int i = 0; i < active.GetNumInList(); ++i) {
        auto* v = active[i];
        if (!v || !v->callback_ai) continue;
        auto* arrow = v->callback_ai->CastTo<oCAIArrow>();
        if (arrow && arrow->owner == player && !arrow->collisionOccured) {
            projectile = true;
            break;
        }
    }
#ifdef GOTHICTEST_G1
    constexpr bool classic = true;
#else
    const bool classic = oCGame::s_bUseOldControls != 0;
#endif
    std::ostringstream out;
    out << std::boolalpha << "{\"weapon\":" << (mode == NPC_WEAPON_BOW ? "\"bow\"" :
        mode == NPC_WEAPON_CBOW ? "\"crossbow\"" : "null")
        << ",\"classic\":" << classic << ",\"ammoId\":" << ammo
        << ",\"ammo\":" << (ammo > 0 ? player->inventory2.GetAmount(ammo) : 0)
        << ",\"loaded\":" << inHand << ",\"aiming\":" << bool(ani && ani->IsAiming())
        << ",\"didShoot\":" << bool(player->didShoot) << ",\"projectile\":" << projectile
        << ",\"focused\":" << (player->GetFocusVob() == target)
        << ",\"distance\":" << (visible ? std::to_string(distance) : "null")
        << ",\"inRange\":" << bool(visible && focus && focus->IsNpcInRange(distance))
        << ",\"hp\":" << (visible ? std::to_string(target->attribute[NPC_ATR_HITPOINTS]) : "null") << '}';
    return {out.str()};
}
}

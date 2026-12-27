#include "LiveCombat.hpp"
#include "Inspect.hpp"
#include <cmath>
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

namespace {
// Prefer a live combo window bound to the exact active animation. A mod
// or monster can omit combat markers, so label frame estimates separately.
void attackWindow(std::ostream& out, oCNpc* npc, bool attacking) {
    auto* visual = npc->GetVisual();
    auto* model = visual ? visual->CastTo<zCModel>() : nullptr;
    auto* ctrl = npc->anictrl;
    const char* phase = nullptr;
    const char* method = nullptr;
    int opt = 0, end = 0;
    zCModelAniActive* selected = nullptr;
    if (model) for (int i = 0; i < model->numActiveAnis && i < zMDL_MAX_ANIS_PARALLEL; ++i) {
        auto* channel = model->aniChannels[i];
        auto* ani = channel ? channel->protoAni : nullptr;
        if (!ani || channel->isFadingOut || !std::isfinite(channel->actFrame)) continue;
        if (!selected) selected = channel;
        const std::string name = ani->GetAniName().ToChar();
        const bool strike = name.find("ATTACK") != std::string::npos ||
            name.find("BITE") != std::string::npos || name.find("SHOOT") != std::string::npos;
        if (!strike && !(attacking && ctrl && ctrl->hitAniID == ani->aniID)) continue;
        if (ani->numFrames < 2) continue;
        selected = channel;
        if (ctrl && ctrl->comboNr >= 0 && ctrl->comboNr < ANI_MAX_HIT) {
            const auto& hit = ctrl->comboInfo[ctrl->comboNr];
            if (hit.hitAni == ani->aniID && hit.hitOptFrame > 0 && hit.hitEndFrame >= hit.hitOptFrame &&
                hit.hitEndFrame <= ani->numFrames) {
                opt = hit.hitOptFrame;
                end = hit.hitEndFrame;
                method = "combo";
            }
        }
        if (!method) {
            opt = (std::max)(1, int(ani->numFrames * .40f));
            end = int(ani->numFrames * .65f);
            method = "estimated";
        }
        phase = channel->actFrame < opt ? "wind-up" : channel->actFrame <= end ? "active" : "recovery";
        break;
    }
    out << ",\"animations\":";
    writeAnimations(out, npc);
    out << ",\"phase\":" << (phase ? quote(phase) : "null")
        << ",\"phaseSource\":" << (method ? quote(method) : "null");
    if (phase) out << ",\"activeStart\":" << opt << ",\"activeEnd\":" << end;
    if (selected) {
        out << ",\"animation\":" << text(selected->protoAni->GetAniName())
            << ",\"frame\":" << selected->actFrame << ",\"frameCount\":" << selected->protoAni->numFrames;
    } else out << ",\"animation\":null,\"frame\":null,\"frameCount\":null";
}
}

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
        << ",\"aiState\":" << text(npc->state.curState.name)
        << ",\"staggered\":" << (body == BS_STUMBLE);
    attackWindow(out, npc, striking);
}

// Read the floor polygon at the proposed footstep. Ownership does not prove that
// the scripts would grant or refuse entry. Never run their permission checks.
bool enteringPrivate(const zCPolygon* floor, std::ostream* details) {
    auto& tree = ogame->GetWorld()->bspTree;
    auto* manager = ogame->GetPortalRoomManager();
    if (!floor || !floor->flags.sectorPoly || !manager || floor->flags.sectorIndex >= tree.sectorList.GetNumInList()) {
        if (details) *details << "null";
        return false;
    }
    auto* sector = tree.sectorList[floor->flags.sectorIndex];
    if (!sector || !sector->sectorName.Length()) {
        if (details) *details << "null";
        return false;
    }
    const auto index = manager->GetPortalRoomIndex(sector->sectorName);
    auto* room = index >= 0 && index < manager->portals.GetNumInList() ? manager->portals[index] : nullptr;
    const bool owned = room && (room->ownerNpc.Length() || room->ownerGuild > 0);
    const bool entering = owned && room != manager->curPlayerRoom &&
        (!player->groundPoly || !player->groundPoly->flags.sectorPoly ||
         player->groundPoly->flags.sectorIndex != floor->flags.sectorIndex);
    if (!details) return entering;
    *details << "{\"sector\":" << text(sector->sectorName)
        << ",\"owner\":" << (room && room->ownerNpc.Length() ? text(room->ownerNpc) : "null")
        << ",\"ownerGuild\":" << (room && room->ownerGuild > 0 ? std::to_string(room->ownerGuild) : "null")
        << ",\"private\":" << owned << ",\"entering\":" << entering
        << ",\"permission\":null}";
    return entering;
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

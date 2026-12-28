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
zCModel* modelOf(oCNpc* npc) {
    auto* visual = npc->GetVisual();
    return visual ? visual->CastTo<zCModel>() : nullptr;
}

bool usable(zCModelAniActive* channel) {
    return channel && channel->protoAni && !channel->isFadingOut && std::isfinite(channel->actFrame);
}

AttackWindow windowOf(const oCAniCtrl_Human* ctrl, const zCModelAniActive* channel) {
    const auto* ani = channel->protoAni;
    if (ctrl && ctrl->hitAniID == ani->aniID)
        return attackWindow(ctrl->comboInfo, ctrl->comboMax, ctrl->comboNr, ctrl->comboCanHit,
                            ani->numFrames, channel->actFrame);
    return estimatedWindow(ani->numFrames);
}

void writeAttack(std::ostream& out, oCNpc* npc, bool attacking, StrikeCursor& cursor, unsigned& serial, int tick) {
    auto* model = modelOf(npc);
    auto* ctrl = npc->anictrl;
    const char* phase = nullptr;
    AttackWindow window{};
    zCModelAniActive* selected = nullptr;
    if (model) for (int i = 0; i < model->numActiveAnis && i < zMDL_MAX_ANIS_PARALLEL; ++i) {
        auto* channel = model->aniChannels[i];
        if (!usable(channel)) continue;
        auto* ani = channel->protoAni;
        if (!selected) selected = channel;
        const std::string name = ani->GetAniName().ToChar();
        const bool strike = name.find("ATTACK") != std::string::npos ||
            name.find("BITE") != std::string::npos || name.find("SHOOT") != std::string::npos;
        if (!strike && !(attacking && ctrl && ctrl->hitAniID == ani->aniID)) continue;
        if (ani->numFrames < 2) continue;
        selected = channel;
        window = windowOf(ctrl, channel);
        phase = cursor.update(serial, tick, ani->aniID, channel->actFrame, window);
        break;
    }
    if (!phase) cursor = {};
    out << ",\"animations\":";
    writeAnimations(out, npc);
    const bool native = phase && window.index >= 0;
    out << ",\"phase\":" << (phase ? quote(phase) : "null")
        << ",\"phaseSource\":" << (phase ? quote(native ? "combo" : "estimated") : "null")
        << ",\"attackId\":" << (phase ? std::to_string(cursor.id) : "null")
        << ",\"comboIndex\":" << (native ? std::to_string(window.index) : "null")
        << ",\"hitFrame\":" << (native ? std::to_string(window.marker) : "null");
    if (phase) out << ",\"activeStart\":" << window.marker << ",\"activeEnd\":" << window.end;
    if (selected) {
        out << ",\"animation\":" << text(selected->protoAni->GetAniName())
            << ",\"frame\":" << selected->actFrame << ",\"frameCount\":" << selected->protoAni->numFrames;
    } else out << ",\"animation\":null,\"frame\":null,\"frameCount\":null";
}
}

// Between client polls the same channel can finish and restart at a higher
// frame than the last observation. Follow only an already witnessed strike.
void trackStrike(oCNpc* npc, StrikeCursor& cursor, unsigned& serial, int tick) {
    auto* model = modelOf(npc);
    if (model) for (int i = 0; i < model->numActiveAnis && i < zMDL_MAX_ANIS_PARALLEL; ++i) {
        auto* channel = model->aniChannels[i];
        if (!usable(channel) || channel->protoAni->aniID != cursor.animation) continue;
        cursor.update(serial, tick, cursor.animation, channel->actFrame, windowOf(npc->anictrl, channel));
        return;
    }
    cursor = {};
}

// Sample before OnDamage can replace an animation or remove its source.
unsigned attackContact(oCNpc* npc, oCNpc* victim, StrikeCursor& cursor, unsigned& serial, int tick) {
    auto* ctrl = npc->anictrl;
    if (!ctrl || (ctrl->hitTarget && ctrl->hitTarget != victim)) return 0;
    auto* model = modelOf(npc);
    if (model) for (int i = 0; i < model->numActiveAnis && i < zMDL_MAX_ANIS_PARALLEL; ++i) {
        auto* channel = model->aniChannels[i];
        if (!usable(channel) || channel->protoAni->aniID != ctrl->hitAniID) continue;
        const auto window = windowOf(ctrl, channel);
        if (window.index < 0 || channel->actFrame < window.marker || channel->actFrame > window.end) continue;
        cursor.update(serial, tick, ctrl->hitAniID, channel->actFrame, window, true);
        return cursor.id;
    }
    return 0;
}

void writeFighter(std::ostream& out, oCNpc* npc, StrikeCursor& cursor, unsigned& serial, int tick) {
    const auto body = npc->GetBodyState() & BS_MAX;
    const bool dead = npc->IsDead() != 0;
    auto* msg = npc->eventManager ? npc->eventManager->GetActiveMessage() : nullptr;
    auto* attack = msg ? msg->CastTo<oCMsgAttack>() : nullptr;
    const bool striking = body == BS_HIT || (attack &&
        (attack->subType <= oCMsgAttack::EV_ATTACKFINISH || attack->subType == oCMsgAttack::EV_SHOOTAT ||
         attack->subType == oCMsgAttack::EV_ATTACKBOW || attack->subType == oCMsgAttack::EV_ATTACKMAGIC));
    out << ",\"targetingHero\":" << (npc->enemy == player)
        << ",\"attacking\":" << striking << ",\"dead\":" << dead
        << ",\"knockout\":" << (!dead && npc->IsUnconscious())
        << ",\"moving\":" << (body == BS_RUN || body == BS_WALK)
        << ",\"routine\":" << bool(npc->state.curState.isRtnState)
        << ",\"aiState\":" << text(npc->state.curState.name)
        << ",\"staggered\":" << (body == BS_STUMBLE);
    writeAttack(out, npc, striking, cursor, serial, tick);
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

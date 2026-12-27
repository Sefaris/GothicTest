#include "LiveWorld.hpp"
#include "LiveCombat.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
struct Barrier {
    const char* kind;
    int state = 0;
    bool locked = false;
    bool occupied = false;
};

Barrier classify(zCVob* v) {
    if (!v) return {"wall"};
    if (v->CastTo<oCNpc>()) return {"npc"};
    if (auto* gate = v->CastTo<zCMover>())
        return {gate->moverState == zCMover::MOVER_STATE_CLOSED ? "closed-gate" : "mover", int(gate->moverState), gate->moverLocked != 0};
    if (auto* mob = v->CastTo<oCMobInter>()) {
        auto* lock = mob->CastTo<oCMobLockable>();
        const bool occupied = mob->npcsCurrent != 0;
        return {mob->CastTo<oCMobDoor>() ? "door" : occupied ? "occupied-vob" : "vob",
            mob->GetState(), lock && lock->locked, occupied};
    }
    return {"vob"};
}

void describeBarrier(std::ostream& out, zCVob* object, const std::string& id) {
    const auto b = classify(object);
    out << "\"kind\":" << quote(b.kind) << ",\"id\":" << (id.empty() ? "null" : quote(id))
        << ",\"state\":" << b.state << ",\"locked\":" << b.locked << ",\"occupied\":" << b.occupied;
    auto* door = object ? object->CastTo<oCMobDoor>() : nullptr;
    if (!door) return;
    // Never run script conditions to discover access rights. The normal
    // interaction command still checks the engine immediately before input.
    const bool ready = !b.locked && !b.occupied && player->GetFocusVob() == door &&
        !player->GetInteractMob() && player->GetWeaponMode() == NPC_WEAPON_NONE &&
        !inDialogue() && !player->inventory2.IsOpen() && !player->IsDead() && !player->IsUnconscious();
    out << ",\"canInteract\":";
    if (ready && door->conditionFunc.Length()) out << "null";
    else out << bool(ready && door->CanInteractWith(player));
}

struct Contact {
    const char* kind = nullptr;
    zCVob* object = nullptr;
    zVEC3 pos{0.f, 0.f, 0.f};
    float distance = 0;
    float difference = 0;
    std::string access;
};

struct Body {
    float radius;
    float height;
    float step;
};

Body body() {
    const auto box = player->GetBBox3DLocal();
    const auto span = box.maxs - box.mins;
    const auto* ai = player->GetAnictrl();
    const float step = ai ? ai->config.zMV_STEP_HEIGHT : 40.f;
    return {std::clamp((std::min)(span.n[0], span.n[2]) * .5f, 20.f, 36.f),
        std::clamp(span.n[1], 150.f, 200.f), std::clamp(step, 25.f, 55.f)};
}

Contact probe(const zVEC3& origin, const zVEC3& front, float length, Body body, bool allowPrivate) {
    auto* world = ogame->GetWorld();
    constexpr int solid = zTRACERAY_STAT_POLY | zTRACERAY_VOB_IGNORE_NO_CD_DYN;
    constexpr int ground = solid | zTRACERAY_VOB_IGNORE_CHARACTER;
    const auto& hit = world->traceRayReport;
    if (!world->TraceRayNearestHit(origin, zVEC3(0.f, -320.f, 0.f), player, ground))
        return {"cliff", nullptr, origin};
    const float floor = hit.foundIntersection.n[1];
    const zVEC3 side(front.n[2], 0.f, -front.n[0]);
    const int segments = static_cast<int>(std::ceil(length / 32.f));
    const float stride = length / segments;
    float bottom[] = {floor, floor, floor};
    float previousRise[] = {0.f, 0.f, 0.f};
    const float widths[] = {0.f, -body.radius, body.radius};
    for (int i = 0; i < segments; ++i) {
        const auto start = origin + front * (i * stride);
        for (int j = 0; j < 3; ++j) {
            auto lane = start + side * widths[j];
            for (float height : {body.step + 6.f, body.height * .55f, body.height - 6.f}) {
                lane.n[1] = bottom[j] + height;
                if (world->TraceRayNearestHit(lane, front * stride, player, solid)) {
                    const auto point = hit.foundIntersection;
                    return {"solid", hit.foundVob, point, i * stride +
                        std::hypot(point.n[0] - lane.n[0], point.n[2] - lane.n[2])};
                }
            }
            auto sample = lane + front * stride;
            sample.n[1] = bottom[j] + body.step + 18.f;
            const float along = (i + 1) * stride;
            if (!world->TraceRayNearestHit(sample, zVEC3(0.f, -340.f, 0.f), player, ground)) {
                sample.n[1] = bottom[j];
                return {"cliff", nullptr, sample, along};
            }
            const auto point = hit.foundIntersection;
            const float rise = point.n[1] - bottom[j];
            if (rise > body.step || rise < -body.step - 12.f) {
                if (hit.foundVob && (hit.foundVob->CastTo<oCMobInter>() || hit.foundVob->CastTo<zCMover>()))
                    return {"solid", hit.foundVob, point, along, rise};
                return {rise > 0 ? "step" : "cliff", nullptr, point, along, rise};
            }
            // A single stair may be high. Reject a sustained slope above
            // 45 degrees over consecutive samples instead of a single riser.
            if (rise * previousRise[j] > 0.f && std::abs(rise + previousRise[j]) > 2.f * stride)
                return {"slope", nullptr, point, along, rise};
            previousRise[j] = rise;
            if (!allowPrivate && !hit.foundVob && enteringPrivate(hit.foundPoly)) {
                std::ostringstream access;
                access << std::boolalpha;
                writeAccess(access, hit.foundPoly);
                return {"private", nullptr, point, along, rise, access.str()};
            }
            bottom[j] = point.n[1];
        }
    }
    return {};
}
}

Reply LiveWorld::barrier(const std::string& name) {
    zCVob* object = nullptr;
    // Movers can be present in the world tree but absent from oCWorld's
    // gameplay VOB list. Resolve against live nodes, never a cached pointer.
    auto* root = &ogame->GetWorld()->globalVobTree;
    for (auto* node = root->firstChild; node;) {
        if (node->data && known_.count(node->data) && id(node->data) == name) {
            object = node->data;
            break;
        }
        if (node->firstChild) {
            node = node->firstChild;
            continue;
        }
        while (node && node != root && !node->next) node = node->parent;
        node = node && node != root ? node->next : nullptr;
    }
    if (!object) return {"null"};
    if (!object->CastTo<oCMobDoor>() && !object->CastTo<zCMover>() && !object->CastTo<oCMobInter>())
        return {"null"};
    std::ostringstream out;
    out << std::boolalpha << '{';
    describeBarrier(out, object, name);
    out << '}';
    return {out.str()};
}

Reply LiveWorld::passage(const Command& c) {
    const auto dx = liveNumber(c.keys[0], -1000, 1000);
    const auto dz = liveNumber(c.keys[1], -1000, 1000);
    const float length = float(liveNumber(c.keys[2], 1, 1500));
    const bool fan = liveNumber(c.keys[3], 0, 1) != 0;
    const bool allowPrivate = liveNumber(c.keys[4], 0, 1) != 0;
    const auto origin = player->GetPositionWorld();
    const auto aim = dx || dz ? zVEC3(float(dx), 0.f, float(dz)) : player->GetAtVectorWorld();
    const float heading = std::atan2(aim.n[0], aim.n[2]);
    const auto shape = body();
    std::ostringstream out;
    out.precision(9);
    out << std::boolalpha << "{\"radius\":" << shape.radius << ",\"height\":" << shape.height
        << ",\"step\":" << shape.step << ",\"directions\":[";
    for (int angle : {0, 30, -30, 60, -60, 90, -90}) {
        if (angle && !fan) break;
        const float a = heading + angle * .01745329252f;
        const auto obstruction = probe(origin, zVEC3(std::sin(a), 0.f, std::cos(a)),
            angle ? 145.f : length, shape, allowPrivate);
        out << (angle ? "," : "") << "{\"angle\":" << angle << ",\"obstacle\":";
        if (!obstruction.kind) out << "null";
        else {
            const auto& p = obstruction.pos;
            out << "{\"point\":[" << p.n[0] << ',' << p.n[1] << ',' << p.n[2]
                << "],\"distance\":" << obstruction.distance << ",\"rise\":" << obstruction.difference << ',';
            if (std::string(obstruction.kind) == "solid")
                describeBarrier(out, obstruction.object, id(obstruction.object));
            else out << "\"kind\":" << quote(obstruction.kind);
            if (!obstruction.access.empty()) out << ",\"access\":" << obstruction.access;
            out << '}';
        }
        out << '}';
    }
    out << "]}";
    return {out.str()};
}
}

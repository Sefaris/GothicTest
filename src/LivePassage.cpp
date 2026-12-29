#include "LiveWorld.hpp"
#include "Waypoints.hpp"
#include "LocalGeometry.hpp"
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

Contact probe(const zVEC3& origin, const zVEC3& front, float length, Body body, bool allowPrivate,
              float* startFloor = nullptr, float* endFloor = nullptr) {
    auto* world = ogame->GetWorld();
    constexpr int solid = zTRACERAY_STAT_POLY | zTRACERAY_VOB_IGNORE_NO_CD_DYN;
    constexpr int ground = solid | zTRACERAY_VOB_IGNORE_CHARACTER;
    const auto& hit = world->traceRayReport;
    if (!world->TraceRayNearestHit(origin, zVEC3(0.f, -320.f, 0.f), player, ground))
        return {"cliff", nullptr, origin};
    const float floor = hit.foundIntersection.n[1];
    if (startFloor) *startFloor = floor;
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
                if (startFloor) return {"private", nullptr, point, along, rise};
                std::ostringstream access;
                access << std::boolalpha;
                writeAccess(access, hit.foundPoly);
                return {"private", nullptr, point, along, rise, access.str()};
            }
            bottom[j] = point.n[1];
        }
    }
    if (endFloor) *endFloor = bottom[0];
    return {};
}
}

bool localAnchor(const zVEC3& position) {
    const auto origin = player->GetPositionWorld();
    const auto d = position - origin;
    const float length = std::hypot(d.n[0], d.n[2]);
    if (!localGeometry::withinReach(length,d.n[1])) return false;
    if (length <= 1.f) return true;
    float floor = 0.f;
    return !probe(origin, zVEC3(d.n[0]/length, 0.f, d.n[2]/length), length, body(), false, &floor).kind;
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

Reply LiveWorld::passage(const Command& c, int tick) {
    const bool ring = c.name == "geometry";
    const bool arc = c.name == "arc";
    const bool local = c.name != "passage";
    if (local && (!boundGeneration_ || boundGeneration_ != generation() || ogame->inLoadSaveGame))
        throw std::runtime_error("Live geometry generation unavailable");
    const auto dx = ring || arc ? 0 : liveNumber(c.keys[0], -1000, 1000);
    const auto dz = ring || arc ? 0 : liveNumber(c.keys[1], -1000, 1000);
    const float length = arc ? localGeometry::arcReach :
        float(liveNumber(c.keys[ring ? 0 : 2], 1, local ? localGeometry::range : 1500));
    const bool fan = !ring && !arc && liveNumber(c.keys[3], 0, 1) != 0;
    const bool allowPrivate = !local && liveNumber(c.keys[4], 0, 1) != 0;
    const auto origin = player->GetPositionWorld();
    const auto aim = dx || dz ? zVEC3(float(dx), 0.f, float(dz)) : player->GetAtVectorWorld();
    const float heading = std::atan2(aim.n[0], aim.n[2]);
    const auto shape = body();
    std::ostringstream out;
    out.precision(9);
    out << std::boolalpha << "{\"radius\":" << shape.radius << ",\"height\":" << shape.height
        << ",\"step\":" << shape.step;
    if (local) {
        out << ",\"tick\":" << tick << ",\"world\":" << text(ogame->GetGameWorld()->worldName)
            << ",\"stateGeneration\":" << boundGeneration_ << ",\"range\":" << length;
    }
    // Sample one bounded movement arc in the same engine tick. The bridge
    // reports clearance only. Turning still requires the regular bound keys.
    if (arc) {
        float floor = 0.f;
        const auto clear = localGeometry::arcClear(heading, liveNumber(c.keys[0], -500, 500), [&](float a) {
            return !probe(origin, zVEC3(std::sin(a), 0.f, std::cos(a)), length, shape, false, &floor).kind;
        });
        return {out.str() + (clear ? ",\"clear\":true}" : ",\"clear\":false}")};
    }
    out << ",\"directions\":[";
    if (ring) {
        // Geometry only. End elevation is unknown on obstruction, with no
        // identifiers, owners, actor classes or rooms behind the first hit.
        for (int angle = 0; angle < 360; angle += 30) {
            const float a = heading + angle * .01745329252f;
            float start = NAN, end = NAN;
            const auto o = probe(origin, zVEC3(std::sin(a), 0.f, std::cos(a)), length,
                                 shape, false, &start, &end);
            const auto kind = localGeometry::surface(o.kind, o.object != nullptr);
            out << (angle ? "," : "") << "{\"angle\":" << angle
                << ",\"floor\":" << (std::isfinite(start) ? std::to_string(start) : "null")
                << ",\"endFloor\":" << (std::isfinite(end) ? std::to_string(end) : "null")
                << ",\"obstacle\":" << (kind ? quote(kind) : "null")
                << ",\"distance\":" << (kind ? (std::min)(o.distance, length) : length) << '}';
        }
        return {out.str() + "]}"};
    }
    for (int angle : {0, 30, -30, 60, -60, 90, -90}) {
        if (angle && !fan) break;
        const float a = heading + angle * .01745329252f;
        float floor = 0.f;
        const auto obstruction = probe(origin, zVEC3(std::sin(a), 0.f, std::cos(a)),
            angle ? 145.f : length, shape, allowPrivate, local ? &floor : nullptr);
        out << (angle ? "," : "") << "{\"angle\":" << angle << ",\"obstacle\":";
        if (!obstruction.kind) out << "null";
        else {
            const auto& p = obstruction.pos;
            out << "{\"point\":[" << p.n[0] << ',' << p.n[1] << ',' << p.n[2]
                << "],\"distance\":" << obstruction.distance << ",\"rise\":" << obstruction.difference << ',';
            if (local)
                out << "\"kind\":" << quote(obstruction.kind);
            else if (std::string(obstruction.kind) == "solid")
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

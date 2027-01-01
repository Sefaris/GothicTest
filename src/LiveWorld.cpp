#include "LiveWorld.hpp"
#include "MobSafety.hpp"
#include "Input.hpp"
#include "LiveCombat.hpp"
#include "LiveItems.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include "Inventory.hpp"
#include "Waypoints.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <unordered_set>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

int liveNumber(const std::string& value, int low, int high) {
    int result = 0;
    const auto* end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end || result < low || result > high)
        throw std::invalid_argument("Live argument out of range");
    return result;
}

namespace {
constexpr float degrees = 57.2957795f;
float distance(const zVEC3& a, const zVEC3& b) {
    return std::hypot(a.n[0] - b.n[0], a.n[1] - b.n[1], a.n[2] - b.n[2]);
}

std::string prefix(zCVob* v) {
    if (!v || v == player || v->GetHomeWorld() != ogame->GetWorld()) return {};
    if (v->CastTo<oCNpc>()) return "npc";
    if (v->CastTo<oCItem>()) return "item";
    if (v->CastTo<oCMobInter>()) return "mob";
    return {};
}

zVEC3 direction(float angle) {
    const auto f = player->GetAtVectorWorld(), r = player->GetRightVectorWorld();
    const float a = angle / degrees;
    return zVEC3(f.n[0] * std::cos(a) + r.n[0] * std::sin(a), 0.f,
        f.n[2] * std::cos(a) + r.n[2] * std::sin(a));
}

float bearing(const zVEC3& point) {
    const auto d = point - player->GetPositionWorld();
    const auto f = player->GetAtVectorWorld(), r = player->GetRightVectorWorld();
    return degrees * std::atan2(d.n[0] * r.n[0] + d.n[2] * r.n[2], d.n[0] * f.n[0] + d.n[2] * f.n[2]);
}

struct Hit {
    bool found;
    float length;
    zVEC3 position;
    zCVob* object;
};

Hit trace(const zVEC3& start, const zVEC3& delta, bool sight = false) {
    auto* world = ogame->GetWorld();
    const int flags = zTRACERAY_STAT_POLY | zTRACERAY_VOB_IGNORE_NO_CD_DYN |
        (sight ? zTRACERAY_POLY_IGNORE_TRANSP : 0);
    if (world->TraceRayNearestHit(start, delta, player, flags)) {
        const auto& hit = world->traceRayReport;
        return {true, distance(start, hit.foundIntersection), hit.foundIntersection, hit.foundVob};
    }
    return {false, distance(start, start + delta), start + delta, nullptr};
}

bool visible(zCVob* v, int fov) {
    if (!v->showVisual || !v->GetVisual()) return false;
    const auto target = v->bbox3D.GetCenter();
    if (fov < 360 && std::abs(bearing(target)) > fov * .5f) return false;
    auto eye = player->GetPositionWorld();
    eye.n[1] += 60;
    const auto ray = trace(eye, target - eye, true);
    return !ray.found || ray.object == v || distance(ray.position, target) < 2;
}

void position(std::ostream& out, const zVEC3& p) {
    out << '[' << p.n[0] << ',' << p.n[1] << ',' << p.n[2] << ']';
}

void describe(std::ostream& out, zCVob* v, const std::string& id, bool seen, const std::string& enemy,
              StrikeCursor& cursor, unsigned& serial, int tick, int fov, bool forward,
              LiveItems* items = nullptr, int radius = 0) {
    const auto pos = v->GetPositionWorld();
    const float d = distance(pos, player->GetPositionWorld());
    const bool focused = player->GetFocusVob() == v;
    out << std::boolalpha << "{\"id\":" << quote(id) << ",\"pos\":";
    position(out, pos);
    out << ",\"distance\":" << d << ",\"bearing\":" << bearing(pos) << ",\"visible\":" << seen
        << ",\"focused\":" << focused;
    bool available = seen && !inDialogue() && !player->IsDead() && !player->IsUnconscious() &&
        !player->inventory2.IsOpen() && !player->GetInteractMob() && player->GetWeaponMode() == NPC_WEAPON_NONE;
    std::string action = "interact " + id;
    if (auto* npc = v->CastTo<oCNpc>()) {
        out << ",\"type\":\"npc\",\"name\":" << text(npc->GetName(0), true)
            << ",\"instance\":" << text(npc->GetInstanceName()) << ",\"hp\":" << npc->attribute[NPC_ATR_HITPOINTS]
            << ",\"hostile\":" << bool(npc->IsHostile(player))
            << ",\"weaponMode\":" << npc->GetWeaponMode() << ",\"fighting\":" << bool(npc->enemy);
        writeFighter(out, npc, cursor, serial, tick);
        if (seen) writeAppearance(out, npc);
        out << ",\"enemy\":" << (enemy.empty() ? "null" : quote(enemy))
            << ",\"target\":" << (npc->enemy == player ? quote("hero") : enemy.empty() ? "null" : quote(enemy))
            << ",\"targetDistance\":";
        if (npc->enemy == player) out << d;
        else if (!enemy.empty()) out << distance(pos, npc->enemy->GetPositionWorld());
        else out << "null";
        available = available && npc->IsHuman() && !npc->IsDead() && !npc->IsHostile(player);
    } else if (auto* item = v->CastTo<oCItem>()) {
        out << ",\"type\":\"item\",\"name\":" << text(item->GetName(0), true)
            << ",\"instance\":" << text(item->GetInstanceName()) << ",\"amount\":" << item->amount;
        const auto sample = !seen ? ItemSample{} : items ? items->sample(item) : inspectWorldItem(item);
        const auto& facts = sample.facts;
        available = available && facts.available();
        // Never expose a holder identity or a hidden inventory. Mask a link
        // whose carrier was not observable from the same forward viewpoint.
        const bool mask = forward && ((sample.host && sample.host != player &&
            (distance(sample.host->GetPositionWorld(), player->GetPositionWorld()) > radius ||
             !visible(sample.host, fov))) || facts.place == ItemPlace::Container);
        if (mask || facts.place == ItemPlace::Unknown) {
            out << ",\"placement\":\"unknown\",\"held\":null,\"attached\":null,\"ground\":null";
        } else {
            out << ",\"placement\":" << quote(placementName(facts.place))
                << ",\"held\":" << (facts.place == ItemPlace::Held)
                << ",\"attached\":" << facts.attached()
                << ",\"ground\":" << (facts.place == ItemPlace::Ground);
        }
        out << ",\"available\":" << available;
        if (!forward && seen && facts.place != ItemPlace::Unknown)
            out << ",\"ownership\":" << quote(facts.claim == Claim::Restricted ? "restricted" :
                facts.claim == Claim::Player ? "player" : "unmarked");
        action = "item pick " + id;
    } else if (auto* mob = v->CastTo<oCMobInter>()) {
        auto* lock = mob->CastTo<oCMobLockable>();
        const char* type = mob->CastTo<oCMobDoor>() ? "door" : mob->CastTo<oCMobContainer>() ? "container" :
            mob->CastTo<oCMobLadder>() ? "ladder" : mob->CastTo<oCMobSwitch>() ? "switch" : "mob";
        out << ",\"type\":" << quote(type) << ",\"name\":" << text(mob->GetName(), true)
            << ",\"scheme\":" << text(mob->GetScemeName()) << ",\"state\":" << mob->GetState()
            << ",\"locked\":" << bool(lock && lock->locked) << ",\"occupied\":" << bool(mob->npcsCurrent);
        available = available && !(lock && lock->locked) && !mob->npcsCurrent;
    }
    // A visible target is not a path guarantee. The approach controller
    // verifies floors, progress and focus again at interaction time.
    out << ",\"actions\":[" << (available ? quote(action) : "") << "]}";
}

void collect(zCArray<zCVob*>& vobs, float radius) {
    auto* root = ogame->GetWorld()->bspTree.bspRoot;
    if (!root) throw std::runtime_error("World BSP unavailable");
    zTBBox3D bounds;
    const auto p = player->GetPositionWorld();
    const zVEC3 extent(radius, radius, radius);
    bounds.mins = p - extent;
    bounds.maxs = p + extent;
    root->CollectVobsInBBox3D(vobs, bounds);
}

Reply probe(const Command& c) {
    const float angle = float(liveNumber(c.keys.at(0), -180, 180));
    const float range = float(liveNumber(c.keys.at(1), 1, 10000));
    const auto p = player->GetPositionWorld();
    const auto offset = direction(angle) * range;
    const auto ray = trace(p, offset);
    const auto floor = trace(ray.found ? ray.position : p + offset, zVEC3(0, -400.f, 0));
    std::ostringstream out;
    out << std::boolalpha << "{\"hit\":" << ray.found << ",\"distance\":" << ray.length << ",\"point\":";
    position(out, ray.position);
    out << ",\"floor\":" << (floor.found ? std::to_string(floor.position.n[1]) : "null") << ",\"access\":";
    writeAccess(out, floor.found ? ogame->GetWorld()->traceRayReport.foundPoly : nullptr);
    out << '}';
    return {out.str()};
}
}

void LiveWorld::reset() {
    lootPane_ = {};
    guard_.clear();
    events.reset();
    known_.clear();
    heroStrike_ = {};
    trackingNpc_ = false;
    trackedSerial_ = attackSerial_;
    hits_.reset();
    world_ = nullptr;
    interaction_.clearHistory();
    journal_.reset();
}

// Resolve the damaged participants while this frame is still current, after
// OnDamage has returned. Never raycast from the middle of collision handling.
void LiveWorld::observeHits(int tick) {
    auto& ring = hits_.recent;
    if (!hits_.serial || ring[(hits_.serial-1)%ring.size()].tick != tick) return;
    std::unordered_set<int> seen{0};
    const auto here = player->GetPositionWorld();
    zCArray<zCVob*> nearby;
    collect(nearby, 1500);
    for (int i = 0; i < nearby.GetNumInList(); ++i) {
        auto* v = nearby[i];
        if (!v || !known_.count(v) || distance(here, v->GetPositionWorld()) > 1500) continue;
        auto* npc = v->CastTo<oCNpc>();
        const auto& known = known_.at(v);
        if (npc && known.node == v->globalVobTreeNode && known.instance == npc->GetInstance() &&
            visible(v, 120)) seen.insert(int(known.serial));
    }
    for (unsigned i = hits_.serial > ring.size() ? hits_.serial - unsigned(ring.size()) : 0;
         i < hits_.serial; ++i) {
        auto& e = ring[i%ring.size()];
        if (e.tick != tick || !e.serial || e.publicId) continue;
        e.sourceSeen = seen.count(e.source) != 0;
        e.targetSeen = seen.count(e.target) != 0;
        if (e.target == 0 || (e.sourceSeen && e.targetSeen)) e.publicId = ++hits_.publicSerial;
    }
}

void LiveWorld::frame(int tick) {
    bind();
    events.sync(tick);
    observeHits(tick);
    interaction_.frame();
    if (!world_ || world_ != ogame->GetWorld()) return;
    if (lootPane_.tracking() && player && !ogame->inLoadSaveGame) {
        const auto pane = externalPane(oCItemContainer::contList.next,
            static_cast<oCItemContainer*>(&player->inventory2));
        lootPane_.observe(pane.view, pane.ambiguous);
    }
    if (heroStrike_.id && player) trackStrike(player, heroStrike_, attackSerial_, tick);
    if (!trackingNpc_ && trackedSerial_ == attackSerial_) return;
    trackingNpc_ = false;
    auto& active = world_->activeVobList;
    for (int i = 0; i < active.GetNumInList(); ++i) {
        auto* v = active[i];
        const auto it = known_.find(v);
        if (!v || it == known_.end() || !it->second.strike.id) continue;
        auto& seen = it->second;
        auto* npc = v->CastTo<oCNpc>();
        if (!npc || seen.node != v->globalVobTreeNode || seen.instance != npc->GetInstance()) {
            seen.strike = {};
            continue;
        }
        trackStrike(npc, seen.strike, attackSerial_, tick);
        if (seen.strike.id) trackingNpc_ = true;
    }
    trackedSerial_ = attackSerial_;
}

std::string LiveWorld::id(zCVob* v) {
    const auto kind = v && v->CastTo<zCMover>() ? std::string("gate") : prefix(v);
    if (kind.empty()) return {};
    const int instance = (kind == "mob" || kind == "gate") ? -1 : static_cast<oCVob*>(v)->GetInstance();
    auto& seen = known_[v];
    if (!seen.serial || seen.node != v->globalVobTreeNode || seen.instance != instance)
        seen = {v->globalVobTreeNode, instance, ++lastId_, {}};
    return kind + ":" + std::to_string(seen.serial);
}

zCVob* LiveWorld::resolve(const std::string& name) {
    auto* world = ogame->GetGameWorld();
    for (auto it = world->voblist->next; it; it = it->next) {
        auto* v = it->data;
        if (v && known_.count(v) && id(v) == name) return v;
    }
    throw std::runtime_error("Unknown or expired entity");
}

Reply LiveWorld::observe(const Command& c, int tick) {
    const auto& kind = c.keys.at(0);
    if (kind != "all" && kind != "item" && kind != "npc" && kind != "mob")
        throw std::invalid_argument("Invalid entity kind");
    const int radius = liveNumber(c.keys.at(1), 1, 10000);
    const int fov = liveNumber(c.keys.at(2), 1, 360);
    const int limit = liveNumber(c.keys.at(3), 1, 100);
    const bool diagnostic = liveNumber(c.keys.at(4), 0, 1) != 0;
    const auto pos = player->GetPositionWorld(), f = player->GetAtVectorWorld();
    zCArray<zCVob*> vobs;
    // Include possible carriers of items near the query boundary. Only
    // targets within the original radius may receive IDs or be returned.
    collect(vobs, float(radius) + (kind == "item" || kind == "all" ? hostMargin : 0.f));
    std::vector<std::pair<float, zCVob*>> objects;
    for (int i = 0; i < vobs.GetNumInList(); ++i) {
        auto* v = vobs[i];
        const auto type = prefix(v);
        if (type.empty() || (kind != "all" && kind != type)) continue;
        const float d = distance(pos, v->GetPositionWorld());
        if (d <= radius) objects.emplace_back(d, v);
    }
    std::sort(objects.begin(), objects.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<std::pair<zCVob*, bool>> selected;
    LiveItems items;
    for (const auto& entry : objects) {
        auto* v = entry.second;
        const bool seen = visible(v, fov);
        if (!seen && !diagnostic) continue;
        selected.emplace_back(v, seen);
        if (seen && v->CastTo<oCItem>()) items.track(v);
        if (int(selected.size()) >= limit) break;
    }
    // One local carrier pass per observation, skipped for an empty selection.
    items.collect(vobs);
    std::ostringstream out;
    out.precision(9);
    out << std::boolalpha << "{\"tick\":" << tick << ",\"world\":" << text(ogame->GetGameWorld()->worldName)
        << ",\"hero\":{\"hp\":" << player->attribute[NPC_ATR_HITPOINTS]
        << ",\"heading\":" << std::fmod(360.f + degrees * std::atan2(f.n[0], f.n[2]), 360.f)
        << ",\"weaponMode\":" << player->GetWeaponMode() << ",\"pos\":";
    position(out, pos);
    writeFighter(out, player, heroStrike_, attackSerial_, tick);
    auto* focused = player->GetFocusVob();
    const auto focus = c.name != "forward" || (focused && visible(focused, fov)) ? id(focused) : std::string{};
    out << "},\"focus\":" << (focus.empty() ? "null" : quote(focus)) << ",\"nearby\":[";
    int count = 0;
    for (const auto& [v, seen] : selected) {
        if (count++) out << ',';
        auto* npc = v->CastTo<oCNpc>();
        // Identify only targets present and visible in this scan.
        std::string enemy;
        if (npc && npc->enemy && npc->enemy != player) {
            for (const auto& candidate : objects) {
                if (candidate.second == npc->enemy && visible(candidate.second, fov)) {
                    enemy = id(candidate.second);
                    break;
                }
            }
        }
        const auto name = id(v);
        describe(out, v, name, seen, enemy, known_.at(v).strike, attackSerial_, tick, fov,
            c.name == "forward", &items, radius);
    }
    const auto blocked = [&](float angle) { return trace(pos, direction(angle) * 100.f).found; };
    out << "],\"blocked\":{\"forward\":" << blocked(0) << ",\"left\":" << blocked(-90)
        << ",\"right\":" << blocked(90) << "},\"dialog\":";
    auto& d = oCInformationManager::GetInformationManager();
    out << interaction_.dialog(inDialogue() ? quote(id(d.Npc)) : "null").json;
    hits_.write(out, tick, c.name == "forward");
    out << '}';
    return {out.str()};
}

Reply LiveWorld::entity(const Command& c, int tick) {
    const auto& name = c.keys.at(0);
    auto* v = resolve(name);
    const bool seen = visible(v, 360);
    if (!seen && !(c.name == "inspect" && c.keys.size() == 2 && c.keys[1] == "all"))
        throw std::runtime_error("Entity is no longer visible");
    if (c.name == "approach") return routeTo(v->GetPositionWorld());
    if (c.name == "ready") {
        if (player->IsDead() || player->IsUnconscious() || inDialogue() || player->inventory2.IsOpen() ||
            player->GetWeaponMode() != NPC_WEAPON_NONE || player->GetInteractMob())
            throw std::runtime_error("Hero is not free to interact");
        if (auto* item = v->CastTo<oCItem>(); item && !inspectWorldItem(item).facts.available())
            throw std::runtime_error("Item unavailable for pickup");
        if (player->GetFocusVob() != v) throw std::runtime_error("Target is not in focus");
        if (auto* lock = v->CastTo<oCMobLockable>(); lock && lock->locked)
            throw std::runtime_error("Object is locked");
        if (auto* mob = v->CastTo<oCMobInter>(); mob && !mob->CanInteractWith(player))
            throw std::runtime_error("Cannot interact with this object");
        if (auto* npc = v->CastTo<oCNpc>(); npc && (!npc->IsHuman() || npc->IsDead() || npc->IsHostile(player)))
            throw std::runtime_error("Cannot speak to this NPC");
        return {"true"};
    }
    std::ostringstream out;
    out.precision(9);
    std::string enemy;
    if (auto* npc = v->CastTo<oCNpc>(); npc && npc->enemy && npc->enemy != player) {
        auto* world = ogame->GetGameWorld();
        for (auto it = world->voblist->next; it; it = it->next) {
            if (it->data == npc->enemy && visible(it->data, 360)) {
                enemy = id(it->data);
                break;
            }
        }
    }
    describe(out, v, name, seen, enemy, known_.at(v).strike, attackSerial_, tick, 360, false);
    return {out.str()};
}

void LiveWorld::bind() {
    const auto* name = ogame->GetGameWorld()->worldName.ToChar();
    const bool changed = world_ != ogame->GetWorld() || worldName_ != name;
    if (changed && world_ && boundGeneration_ == generation()) invalidate();
    if (changed || boundGeneration_ != generation()) {
        reset();
        boundGeneration_ = generation();
        world_ = ogame->GetWorld();
        worldName_ = name;
    }
}

namespace {
std::string tradingBalance() {
#ifndef GOTHICTEST_G1
    // A packed inventory can hide additional stacks. Do not materialize
    // them or infer zero from an absent item. The unit comes from the game.
    auto& inv = player->inventory2;
    if (inv.packString.Length()) return "null";
    const int currency = oCItemContainer::GetCurrencyInstance();
    if (currency < 0) return "null";
    long long total = 0;
    std::string unit;
    for (auto node = inv.inventory.next; node; node = node->next) {
        auto* item = node->data;
        if (!item || item->GetInstance() != currency) continue;
        const auto label = item->GetName(0);
        if (!label.Length() || item->amount <= 0) return "null";
        const auto name = text(label, true);
        if (!unit.empty() && unit != name) return "null";
        unit = name;
        total += item->amount;
        if (total > 2147483647) return "null";
    }
    if (total) return "{\"kind\":\"trade\",\"source\":\"inventory\",\"unit\":" +
        unit + ",\"amount\":" + std::to_string(total) + "}";
#endif
    return "null";
}
}

std::string LiveWorld::context(int tick) {
    if (!boundGeneration_ || boundGeneration_ != generation() || ogame->inLoadSaveGame)
        throw std::runtime_error("Live generation unavailable");
    events.sync(tick);
    auto& d = oCInformationManager::GetInformationManager();
    const auto partner = inDialogue() && d.Npc ? quote(id(d.Npc)) : "null";
    std::ostringstream out;
    out << "{\"stateGeneration\":" << boundGeneration_ << ",\"tick\":" << tick
        << ",\"world\":" << text(ogame->GetGameWorld()->worldName)
        << ",\"conversation\":" << events.conversation() << ",\"cursor\":" << events.cursor()
        << ",\"dialog\":" << interaction_.dialog(partner, {}, boundGeneration_).json
        << ",\"currency\":" << tradingBalance() << ",\"journal\":" << journal_.read("all", true).json << '}';
    if (boundGeneration_ != generation()) throw std::runtime_error("Dialogue context expired");
    return out.str();
}

Reply LiveWorld::run(const Command& c, int tick) {
    bind();
    const size_t n = c.keys.size();
    if (c.name == "mobstate" && !n) {
        if (!boundGeneration_ || boundGeneration_ != generation() || ogame->inLoadSaveGame)
            throw std::runtime_error("Live generation unavailable");
        const auto body = player->GetBodyState();
        const auto* ani = player->GetAnictrl();
        const bool standing = ani && player->GetAnictrl()->IsStanding() && (body & BS_MAX) == BS_STAND;
        auto* current = player->GetInteractMob();
        auto* mob = currentMob(player, current);
        const auto mobId = mob ? id(mob) : std::string{};
        const bool known = mob && !mobId.empty();
        const bool settled = known && mob->GetModel() && player->GetModel() &&
            mob->state == mob->state_target && mob->IsInState(player, mob->state);
#ifdef GOTHICTEST_G1
        const bool requested = false;
        const bool releaseSupported = false; // G1 ordinary release still needs a live fixture.
        const char* baseDownAvailable = "null";
#else
        const bool requested = known && mob->GetDirection() == oCMobInter::MOBINTER_DIRECTION_DOWN;
        const bool releaseSupported = true;
        const char* baseDownAvailable = "null";
        if (settled && mob->state >= 0) {
            zSTRING mobAni, npcAni;
            // Deliberately use the base naming rule only; specialized MOBs
            // can override state eligibility. No CanChangeState invocation.
            mob->oCMobInter::GetTransitionNames(mob->state, mob->state - 1, mobAni, npcAni);
            auto available = [](zCModel* model, const zSTRING& name) {
                const int aniId = model->GetAniIDFromAniName(name);
                auto* ani = aniId >= 0 ? model->GetAniFromAniID(aniId) : nullptr;
                return ani && ani->GetAniType() != zMDL_ANI_TYPE_DISABLED;
            };
            baseDownAvailable = available(mob->GetModel(), mobAni) ||
                available(player->GetModel(), npcAni) ? "true" : "false";
        }
#endif
        const auto status = current ? (!known ? "unknown" : settled && !requested ? "active" : "transition") :
            mobBodyBlocked(body) ? "transition" : "idle";
        std::ostringstream result;
        result << std::boolalpha << "{\"stateGeneration\":" << boundGeneration_ << ",\"tick\":" << tick
            << ",\"world\":" << text(ogame->GetGameWorld()->worldName)
            << ",\"bodyState\":" << body << ",\"standing\":" << standing
            << ",\"status\":" << quote(status) << ",\"pointerPresent\":" << bool(current)
            << ",\"owner\":" << (known ? quote("hero") : "null")
            << ",\"mobId\":" << (known ? quote(mobId) : "null")
            << ",\"occupied\":" << (known ? (mob->npcsCurrent > 0 ? "true" : "false") : "null")
            << ",\"state\":" << (known ? std::to_string(mob->state) : "null")
            << ",\"targetState\":" << (known ? std::to_string(mob->state_target) : "null")
            << ",\"releaseRequested\":" << requested << ",\"releaseSupported\":" << releaseSupported
            << ",\"baseDownAnimationAvailable\":" << baseDownAvailable
            << ",\"mobReleaseTraceSupported\":" << mobReleaseTraceSupported()
            << ",\"logicalDownReads\":" << mobInputTrace().reads
            << ",\"logicalDownFrames\":" << mobInputTrace().frames
            << ",\"logicalDownSeconds\":" << std::setprecision(15) << mobInputTrace().seconds << '}';
        return {result.str()};
    }
    if (c.name == "context" && !n) {
        guard_.clear();
        const auto sample = context(tick);
        if (events.conversation()) guard_.arm(sample);
        return {sample};
    }
    if (c.name == "choose" && n == 3) {
        const auto& receipt = c.keys[2];
        guard_.consume(context(tick), receipt);
        const auto conversation = events.conversation();
        if (!conversation || c.keys[1] != std::to_string(generation()))
            throw std::runtime_error("Dialogue generation expired");
        auto& d = oCInformationManager::GetInformationManager();
        if (!inDialogue() || !d.Npc) throw std::runtime_error("Dialogue partner changed");
        LiveEvents::Scope capture(&events, tick);
        interaction_.dialog(quote(id(d.Npc)), c.keys[0], boundGeneration_);
        if (boundGeneration_ != generation() || conversation != events.conversation())
            throw std::runtime_error("Dialogue outcome unknown");
        const auto seq = events.choice(tick, interaction_.lastChoice(), receipt);
        return {"{\"receiptId\":" + quote(receipt) + ",\"seq\":" + std::to_string(seq) +
            ",\"conversation\":" + std::to_string(conversation) +
            ",\"stateGeneration\":" + std::to_string(boundGeneration_) + "}"};
    }
    if (c.name == "history" && n == 2)
        return events.read(liveNumber(c.keys[0], 0, 2147483647), liveNumber(c.keys[1], 1, 100));
    if (c.name == "cursor" && !n) return liveInventoryCursor(tick);
    if (c.name == "loot" && (!n || (n == 1 && c.keys[0] == "1"))) return lootView(tick, n != 0);
    if (c.name == "spell" && !n) return spellView(events);
    if (((c.name == "localwp" || c.name == "graph") && n == 2) ||
        (c.name == "localwp" && n == 3)) return waypointPage(c, tick);
    if (((c.name == "passage" || c.name == "corridor") && n == 5) ||
        (c.name == "geometry" && n == 1) || (c.name == "arc" && n == 1)) return passage(c, tick);
    if (c.name == "barrier" && n == 1) return barrier(c.keys[0]);
    if (c.name == "replan" && n == 3) return waypoints(c);
    if (c.name == "access" && !n) {
        std::ostringstream out;
        out << std::boolalpha;
        writeAccess(out, player->groundPoly);
        return {out.str()};
    }
    if (c.name == "ranged" && n == 1) {
        auto* npc = resolve(c.keys[0])->CastTo<oCNpc>();
        if (!npc) throw std::invalid_argument("Expected an NPC ID");
        return rangedState(npc, visible(npc, 360));
    }
    if (c.name == "contacts" && n == 2) {
        std::ostringstream result;
        result << "{\"tick\":" << tick;
        hits_.write(result, tick, liveNumber(c.keys[1],0,1) != 0, liveNumber(c.keys[0],0,2147483647));
        return {result.str() + "}"};
    }
    if (c.name == "forward" && n == 5) {
        liveNumber(c.keys[1],1,1500);
        liveNumber(c.keys[2],1,120);
        liveNumber(c.keys[4],0,0);
        return observe(c,tick);
    }
    if (c.name == "scan" && n == 5) return observe(c, tick);
    if (c.name == "ray" && n == 2) return probe(c);
    if ((c.name == "inspect" && (n == 1 || (n == 2 && c.keys[1] == "all"))) ||
        ((c.name == "approach" || c.name == "ready") && n == 1)) return entity(c, tick);
    if (((c.name == "nearwp" || c.name == "findwp") && n == 2) ||
        (c.name == "route" && n == 1)) return waypoints(c);
    if ((c.name == "dialog" && !n) || (c.name == "choose" && n == 1)) {
        auto& d = oCInformationManager::GetInformationManager();
        if (n) events.sync(tick);
        auto result = interaction_.dialog(inDialogue() ? quote(id(d.Npc)) : "null", n ? c.keys[0] : "");
        if (n) events.choice(tick, interaction_.lastChoice());
        return result;
    }
    if (c.name == "skip" && !n) return {skipLine() ? "true" : "false"};
    if (c.name == "interacting" && n == 1)
        return {id(currentMob(player, player->GetInteractMob())) == c.keys[0] ? "true" : "false"};
    if (c.name == "journal" && n <= 1) return journal_.read(n ? c.keys[0] : "");
    if (c.name == "flags" && n == 1) return readFlags(c.keys[0]);
    if (c.name == "story" && !n) {
        auto& d = oCInformationManager::GetInformationManager();
        const auto partner = inDialogue() ? quote(id(d.Npc)) : "null";
        return {"{\"tick\":" + std::to_string(tick) + ",\"guild\":" + std::to_string(player->GetTrueGuild()) +
            ",\"lastChoice\":" + interaction_.lastChoice() +
            ",\"dialog\":" + interaction_.dialog(partner).json + "}"};
    }
    if (c.name == "infos" && n == 1) {
        auto* npc = resolve(c.keys[0])->CastTo<oCNpc>();
        if (!npc) throw std::invalid_argument("Expected an NPC ID");
        const bool current = inDialogue() && oCInformationManager::GetInformationManager().Npc == npc;
        if (!current && !visible(npc, 360)) throw std::runtime_error("NPC is no longer visible");
        const auto partner = quote(c.keys[0]);
        return {"{\"npc\":" + partner + ",\"records\":" + readInfos(npc).json +
            ",\"lastChoice\":" + interaction_.lastChoice(partner) +
            ",\"dialog\":" + (current ? interaction_.dialog(partner).json : "null") + "}"};
    }
    if ((c.name == "inventory" && !n) || ((c.name == "use" || c.name == "equip") && n == 1))
        return liveInventory(c);
    throw std::invalid_argument("Invalid live world command");
}
}

#include "Inspect.hpp"
#include "WeaponState.hpp"
#include <ostream>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
std::string asset(zSTRING name) {
    std::string result = name.Length() ? name.ToChar() : "";
    for (char& c : result) if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
    return result;
}

std::string mesh(zSTRING name) {
    auto key = asset(name);
    const auto dot = key.find_last_of('.');
    if (dot != std::string::npos) key.resize(dot);
    return key;
}

std::string visibleArmor(zCModel* model, oCItem* armor) {
    if (!model || !armor) return "null";
    const auto key = mesh(armor->visual_change);
    if (key.empty()) return "null";
    for (int i = 0; i < model->meshLibList.GetNum(); ++i) {
        auto* entry = model->meshLibList[i];
        if (entry && entry->meshLib && mesh(entry->meshLib->GetObjectName()) == key)
            return text(entry->meshLib->GetObjectName());
    }
    return "null";
}

std::string visibleWeapon(zCModel* model, oCItem* weapon) {
    if (!model || !weapon) return "null";
    for (int i = 0; i < model->attachedVobList.GetNum(); ++i) {
        if (model->attachedVobList[i].vob != weapon) continue;
        auto* visual = weapon->GetVisual();
        if (weapon->showVisual && visual && visual->GetVisualName().Length())
            return text(visual->GetVisualName());
    }
    return "null";
}

}

void writeAppearance(std::ostream& out, oCNpc* npc) {
    auto* visual = npc->GetVisual();
    auto* model = visual ? visual->CastTo<zCModel>() : nullptr;
    const auto hand = [](oCVob* v) { return v ? v->CastTo<oCItem>() : nullptr; };
    const auto mode = npc->GetWeaponMode();
    const auto weapons = weaponState(npc->GetEquippedMeleeWeapon(), npc->GetEquippedRangedWeapon(),
        hand(npc->GetLeftHand()), hand(npc->GetRightHand()), mode, ITM_CAT_NF, ITM_CAT_FF);
    out << ",\"bodyState\":" << (npc->GetBodyState() & BS_MAX)
        << ",\"appearance\":{\"armor\":" << visibleArmor(model, npc->GetEquippedArmor())
        << ",\"melee\":" << visibleWeapon(model, weapons.melee)
        << ",\"ranged\":" << visibleWeapon(model, weapons.ranged)
        << ",\"drawn\":" << visibleWeapon(model, weapons.drawn)
        << ",\"style\":null}"; // No edition/profile-verified mapping from visible poses.
}
}

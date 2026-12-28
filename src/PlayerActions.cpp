#include "LiveEvents.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include "Input.hpp"
#include "Inventory.hpp"
#include <sstream>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
Reply lootView() {
    // Never instantiate contents or open a remote inventory. Inspect only the
    // external pane that the player has already opened through the game.
    auto* mob = player->GetInteractMob();
    auto* chest = mob ? mob->CastTo<oCMobContainer>() : nullptr;
    oCItemContainer* pane = chest ? chest->items : openCorpsePane();
    if (inDialogue() || !pane || !pane->IsOpen()) return {"null"};
    auto* item = pane->GetSelectedItem();
    std::ostringstream out;
    out << std::boolalpha << "{\"kind\":" << quote(chest ? "container" : "corpse")
#ifdef GOTHICTEST_G1
        << ",\"transfer\":" << quote(chest ? "action" : "action-right")
#endif
        << ",\"active\":" << bool(pane->IsActive())
        << ",\"selected\":" << (item ? text(item->GetInstanceName()) : "null") << ",\"items\":[";
    bool comma = false;
    auto* contents = pane->GetContents();
    for (auto it = contents ? contents->next : nullptr; it; it = it->next) {
        auto* entry = it->data;
        if (!entry || entry->amount <= 0) continue;
        out << (comma ? "," : "") << "{\"instance\":" << text(entry->GetInstanceName())
            << ",\"name\":" << text(entry->GetName(0), true) << ",\"amount\":" << entry->amount << '}';
        comma = true;
    }
    return {out.str() + "]}"};
}

Reply spellView(const LiveEvents& events) {
    auto* book = player->GetSpellBook();
    auto* spell = book && book->spells.GetNum() ? book->GetSelectedSpell() : nullptr;
    auto* item = spell ? book->GetSpellItem(spell) : nullptr;
    const bool drawn = spell && player->GetWeaponMode() == NPC_WEAPON_MAG;
    const int circle = player->GetTalentSkill(oCNpcTalent::NPC_TAL_MAGE);
    bool met = !item || item->mag_circle <= circle;
    std::ostringstream out;
    out << std::boolalpha << "{\"casts\":" << events.casts << ",\"lastSpell\":" << events.lastSpell
        << ",\"selectorOpen\":" << bool(book && book->open)
        << ",\"selectorMoving\":" << bool(book && book->in_movement)
        << ",\"key3Held\":" << KeyHold::pressed(KEY_3)
        << ",\"castTick\":" << events.castTick << ",\"mana\":" << player->attribute[NPC_ATR_MANA]
        << ",\"manaCost\":null,\"circle\":" << circle << ",\"drawn\":" << drawn
        << ",\"spell\":" << (spell ? std::to_string(spell->spellID) : "null")
        << ",\"instance\":" << (item ? text(item->GetInstanceName()) : "null")
        << ",\"range\":" << (spell && spell->targetCollectRange > 0 ? std::to_string(spell->targetCollectRange) : "null")
        << ",\"requiredCircle\":" << (item ? std::to_string(item->mag_circle) : "null") << ",\"requirements\":[";
    bool comma = false;
    for (int i = 0; item && i < ITM_COND_MAX; ++i) {
        const int a = item->cond_atr[i], n = item->cond_value[i];
        if (n <= 0) continue;
        met = met && a >= 0 && a < NPC_ATR_MAX && player->attribute[a] >= n;
        out << (comma ? "," : "") << "{\"attribute\":" << a << ",\"value\":" << n << '}';
        comma = true;
    }
    out << "],\"status\":" << (spell ? std::to_string(spell->GetSpellStatus()) : "null")
        << ",\"manaInvested\":" << (spell ? std::to_string(spell->manaInvested) : "null")
        << ",\"book\":[";
    const int count = book ? book->GetNoOfSpells() : 0;
    for (int i = 0; i < count && i < book->spells.GetNum(); ++i) {
        auto* entry = book->GetSpell(i);
        auto* source = entry ? book->GetSpellItem(entry) : nullptr;
        // Union takes the book slot, not the held digit or the
        // book's occupied-slot mask. Validate both reverse lookups.
        const int slot = source ? book->GetKeyByItem(source) : -1;
        const bool bound = slot >= 1 && slot <= 7 && book->GetSpellByKey(slot) == entry &&
            book->GetSpellItemByKey(slot) == source;
        // 3 toggles magic. 4..9 and 0 select the registered spell slots.
        const int key = (slot + 3) % 10;
        out << (i ? "," : "") << "{\"index\":" << i
            << ",\"slot\":" << (bound ? std::to_string(slot) : "null")
            << ",\"key\":" << (bound ? std::to_string(key) : "null")
            << ",\"instance\":" << (source ? text(source->GetInstanceName()) : "null")
            << ",\"kind\":" << (source && source->mainflag == ITM_CAT_RUNE ?
                quote(source->HasFlag(ITM_FLAG_MULTI) ? "scroll" : "rune") : "null")
            << ",\"selected\":" << bool(entry && entry == spell)
            << ",\"spell\":" << (entry ? std::to_string(entry->GetSpellID()) : "null") << '}';
    }
    out << "],\"available\":" << bool(drawn && met && !player->IsDead() && !player->IsUnconscious()
        && !player->inventory2.IsOpen() && !inDialogue() && !player->GetInteractMob()) << '}';
    return {out.str()};
}
}

#include "Inventory.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include "Plunder.hpp"
#include "WorldActions.hpp"
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

oCItemContainer* openCorpsePane() {
    if (inDialogue() || player->GetInteractMob()) return nullptr;
    auto* steal = oCNpc::stealcontainer;
    if (steal && steal->IsOpen()) {
        auto* owner = steal->GetOwner();
        if (owner && owner->IsDead()) return steal;
#ifdef GOTHICTEST_G1
        return nullptr;
#endif
    }
#ifdef GOTHICTEST_G1
    // NPC_GAME_PLUNDER is distinct from NPC_GAME_STEAL. The separate
    // oCNpcContainer need not be the static stealcontainer. Keep the
    // base type, since arbitrary mods can also register external panes.
    if (oCNpc::game_mode != NPC_GAME_PLUNDER) return nullptr;
    auto* focus = player->GetFocusNpc();
    return plunderPane(oCItemContainer::contList.next,
        static_cast<oCItemContainer*>(&player->inventory2), !focus || focus->IsDead());
#else
    for (auto it = oCItemContainer::contList.next; it; it = it->next) {
        auto* view = it->data;
        if (view && view != &player->inventory2 && view->invMode == INV_MODE_PLUNDER && view->IsOpen())
            return view;
    }
    return nullptr;
#endif
}

bool selectItem(oCItemContainer& container, int id, int quantity) {
    if (!container.contents) return false;
    int index = 0;
    for (auto node = container.contents->next; node; node = node->next, ++index) {
        auto item = node->data;
        if (!item || item->GetInstance() != id || item->amount < quantity) continue;
        container.selectedItem = index;
        container.CheckSelectedItem();
        if (container.GetSelectedItem() != item) throw std::runtime_error("Item selection failed");
        return true;
    }
    return false;
}

bool selectPlayer(oCNpcInventory& inventory, int id, int quantity) {
    if (selectItem(inventory, id, quantity)) return true;
#ifdef GOTHICTEST_G1
    // Classic shows one category at a time. Next does not wrap at the end.
    auto* item = inventory.IsIn(id, quantity);
    if (!item) return false;
    const int initial = inventory.invnr;
    inventory.SwitchToCategory(inventory.GetCategory(item));
    if (selectItem(inventory, id, quantity)) return true;
    inventory.SwitchToCategory(initial);
#endif
    return false;
}

namespace {
oCItem* selectedItem(oCNpcInventory& inventory) {
    return inventory.IsOpen() && !inDialogue() ? inventory.GetSelectedItem() : nullptr;
}

// A hero inventory can stay open and even active next to another pane.
// Reject every mixed context, including custom containers we cannot classify.
const char* inventoryPane(oCNpcInventory& inventory) {
    if (inDialogue()) {
        auto& info = oCInformationManager::GetInformationManager();
        return info.Mode == oCInformationManager::INFO_MGR_MODE_TRADE ? "trade" : "dialog";
    }
    if (player->IsDead() || player->IsUnconscious()) return "incapacitated";
    auto* mob = player->GetInteractMob();
    if (mob) return mob->CastTo<oCMobContainer>() ? "container" : "interaction";
    if (oCNpc::stealcontainer && oCNpc::stealcontainer->IsOpen()) return "loot";
    for (auto it = oCItemContainer::contList.next; it; it = it->next) {
        auto* other = it->data;
        if (!other || other == &inventory || !other->IsOpen()) continue;
#ifdef GOTHICTEST_G1
        if (openCorpsePane() == other) return "loot";
#else
        if (other->invMode == INV_MODE_CONTAINER) return "container";
        if (other->invMode == INV_MODE_PLUNDER || other->invMode == INV_MODE_STEAL) return "loot";
        if (other->invMode == INV_MODE_BUY || other->invMode == INV_MODE_SELL) return "trade";
#endif
        return "external";
    }
    if (!inventory.IsOpen()) return "closed";
#ifndef GOTHICTEST_G1
    if (inventory.invMode != INV_MODE_DEFAULT) return "external";
#endif
    return inventory.IsActive() ? "hero" : "inactive";
}
}

Reply liveInventoryCursor(int tick) {
    auto& inventory = player->inventory2;
    const std::string pane = inventoryPane(inventory);
    const bool active = pane == "hero";
    std::ostringstream out;
    out << std::boolalpha << "{\"tick\":" << tick << ",\"pane\":" << quote(pane)
        << ",\"open\":" << bool(inventory.IsOpen()) << ",\"active\":" << active
        << ",\"category\":";
#ifdef GOTHICTEST_G1
    if (active && inventory.invnr > INV_NONE && inventory.invnr < INV_MAX) out << inventory.invnr;
    else out << "null";
#else
    out << "null";
#endif
    out << ",\"selected\":";
    auto* item = active ? selectedItem(inventory) : nullptr;
    if (!item || item->amount <= 0) return {out.str() + "null}"};
    out << "{\"instance\":" << text(item->GetInstanceName()) << ",\"name\":" << text(item->GetName(0), true)
        << ",\"amount\":" << item->amount << ",\"equipped\":" << bool(item->HasFlag(ITM_FLAG_ACTIVE))
        << ",\"requirements\":[";
    bool comma = false;
    for (int i = 0; i < ITM_COND_MAX; ++i) {
        const int attribute = item->cond_atr[i], value = item->cond_value[i];
        if (value <= 0) continue;
        out << (comma ? "," : "") << "{\"attribute\":" << attribute << ",\"value\":" << value << ",\"met\":";
        if (attribute >= 0 && attribute < NPC_ATR_MAX) out << (player->attribute[attribute] >= value);
        else out << "null";
        out << '}';
        comma = true;
    }
    return {out.str() + "]}}"};
}

Reply selectedInventoryItem() {
    auto* item = selectedItem(player->inventory2);
    return {item ? quote(item->GetInstanceName().ToChar()) : "null"};
}

void selectInventoryItem(const std::string& name) {
    auto& inventory = player->inventory2;
    if (!inventory.IsOpen() || inDialogue()) throw std::runtime_error("Open the hero inventory first");
    if (!selectPlayer(inventory, itemIndex(name), 1))
        throw std::invalid_argument("Item not in inventory: " + name);
}

} // namespace gothicTest::GT_VARIANT

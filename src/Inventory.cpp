#include "Inventory.hpp"
#include "Dialogue.hpp"
#include "WorldActions.hpp"
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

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

Reply selectedInventoryItem() {
    auto& inventory = player->inventory2;
    if (!inventory.IsOpen() || inDialogue()) return {"null"};
    auto* item = inventory.GetSelectedItem();
    return {item ? quote(item->GetInstanceName().ToChar()) : "null"};
}

void selectInventoryItem(const std::string& name) {
    auto& inventory = player->inventory2;
    if (!inventory.IsOpen() || inDialogue()) throw std::runtime_error("Open the hero inventory first");
    if (!selectPlayer(inventory, itemIndex(name), 1))
        throw std::invalid_argument("Item not in inventory: " + name);
}

} // namespace gothicTest::GT_VARIANT

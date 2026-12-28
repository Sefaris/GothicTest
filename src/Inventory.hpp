#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"

namespace GT_API { class oCItemContainer; class oCNpcInventory; }
namespace gothicTest::GT_VARIANT {
bool selectItem(GT_API::oCItemContainer& container, int id, int quantity);
bool selectPlayer(GT_API::oCNpcInventory& inventory, int id, int quantity);
Reply selectedInventoryItem();
GT_API::oCItemContainer* openCorpsePane();
Reply liveInventoryCursor(int tick);
void selectInventoryItem(const std::string& name);
}

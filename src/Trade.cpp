#include "Trade.hpp"
#include "Dialogue.hpp"
#include <ZenGin/zGothicAPI.h>
#include <sstream>
#include <stdexcept>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
using View = oCViewDialogTrade;

View* active() {
    auto& d = oCInformationManager::GetInformationManager();
    auto view = d.DlgTrade;
    if (!inDialogue() || d.Mode != oCInformationManager::INFO_MGR_MODE_TRADE ||
        !view || !view->IsActive() || !view->DlgInventoryNpc || !view->DlgInventoryPlayer ||
        !view->DlgInventoryNpc->StealContainer || !view->DlgInventoryPlayer->Inventory) return nullptr;
    return view;
}

View& current() {
    auto view = active();
    if (!view) throw std::runtime_error("No active trade window");
    return *view;
}

void writeItems(std::ostream& out, oCItemContainer* container) {
    out << '[';
    bool first = true;
    if (container && container->contents) {
        for (auto node = container->contents->next; node; node = node->next) {
            auto item = node->data;
            if (!item || item->amount < 1) continue;
            if (!first) out << ',';
            first = false;
            out << "{\"instance\":" << quote(item->GetInstanceName().ToChar())
                << ",\"amount\":" << item->amount << ",\"value\":" << item->GetValue() << '}';
        }
    }
    out << ']';
}

bool selectItem(oCItemContainer& container, int id, int quantity) {
    if (!container.contents) return false;
    int index = 0;
    for (auto node = container.contents->next; node; node = node->next, ++index) {
        auto item = node->data;
        if (!item || item->GetInstance() != id || item->amount < quantity) continue;
        container.selectedItem = index;
        container.CheckSelectedItem();
        if (container.GetSelectedItem() != item) throw std::runtime_error("Trade item selection failed");
        return true;
    }
    return false;
}

bool selectPlayer(oCNpcInventory& inventory, int id, int quantity) {
    if (selectItem(inventory, id, quantity)) return true;
#ifdef GOTHICTEST_G1
    // Classic exposes a separate visible list for each inventory category.
    const int initial = inventory.invnr;
    for (int i = 0; i < INV_MAX; ++i) {
        inventory.SwitchNextCategory();
        if (inventory.invnr == initial) break;
        if (selectItem(inventory, id, quantity)) return true;
    }
    inventory.SwitchToCategory(initial);
#endif
    return false;
}
} // namespace

const char* tradeMode() {
    if (!active()) return "null";
#ifdef GOTHICTEST_G1
    return "\"barter\"";
#else
    return "\"gold\"";
#endif
}

Reply inspectTrade() {
    auto& view = current();
    std::ostringstream out;
    out << "{\"mode\":" << tradeMode() << ",\"stock\":";
    writeItems(out, view.DlgInventoryNpc->StealContainer);
#ifdef GOTHICTEST_G1
    if (!view.DlgContainerNpc || !view.DlgContainerPlayer) throw std::runtime_error("Missing barter tray");
    out << ",\"requested\":";
    writeItems(out, view.DlgContainerNpc->ItemContainer);
    out << ",\"offered\":";
    writeItems(out, view.DlgContainerPlayer->ItemContainer);
    out << ",\"requestedValue\":" << view.DlgContainerNpc->Value
        << ",\"offeredValue\":" << view.DlgContainerPlayer->Value;
#endif
    out << '}';
    return {out.str()};
}

void trade(const Command& command) {
    auto& view = current();
    if (command.action == Action::TradeClose) {
#ifdef GOTHICTEST_G1
        view.OnReset();
#endif
        view.OnExit();
        return;
    }
#ifdef GOTHICTEST_G1
    if (command.action == Action::TradeAccept) { view.OnAccept(); return; }
    if (command.action == Action::TradeReset) { view.OnReset(); return; }
    const bool fromMerchant = command.action == Action::TradeRequest;
    if (!fromMerchant && command.action != Action::TradeOffer)
        throw std::invalid_argument("Classic requires a barter offer");
#else
    const bool fromMerchant = command.action == Action::TradeBuy;
    if (!fromMerchant && command.action != Action::TradeSell)
        throw std::invalid_argument("Gold trades settle immediately");
#endif
    const int id = parser->GetIndex(zSTRING(command.name.c_str()));
    if (id < 0) throw std::invalid_argument("Unknown item: " + command.name);
    view.OnSection(fromMerchant ? View::TRADE_SECTION_LEFT_INVENTORY : View::TRADE_SECTION_RIGHT_INVENTORY);
    const auto count = static_cast<short>(command.number);
    if (fromMerchant) {
        if (!selectItem(*view.DlgInventoryNpc->StealContainer, id, count))
            throw std::runtime_error("Merchant cannot supply " + command.name);
#ifdef GOTHICTEST_G1
        // Classic interprets the argument as a bulk-transfer key, not a quantity.
        for (int i = 0; i < count; ++i) view.OnTransferRight(0);
#else
        view.OnTransferRight(count);
#endif
    } else {
        if (!selectPlayer(*view.DlgInventoryPlayer->Inventory, id, count))
            throw std::runtime_error("Hero cannot supply " + command.name);
#ifdef GOTHICTEST_G1
        for (int i = 0; i < count; ++i) view.OnTransferLeft(0);
#else
        view.OnTransferLeft(count);
#endif
    }
}
} // namespace gothicTest::GT_VARIANT

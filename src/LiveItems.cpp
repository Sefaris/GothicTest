#include "LiveItems.hpp"
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

void LiveItems::addHost(zCVob* host) {
    if (!host) return;
    auto inventory = [&](zCListSort<oCItem>* items) {
        if (!items) return;
        // Match pointer identity only. Do not query or unpack any inventory.
        for (auto* node = items->next; node; node = node->next)
            index_.link(host, node->data, &ItemLinks::stored);
    };
    if (auto* actor = host->CastTo<oCNpc>()) {
        index_.link(host, actor->GetLeftHand(), &ItemLinks::hand);
        index_.link(host, actor->GetRightHand(), &ItemLinks::hand);
        index_.link(host, actor->interactItem, &ItemLinks::interaction);
        auto slots = [&](zCArray<TNpcSlot*>& list) {
            for (int i = 0; i < list.GetNum(); ++i)
                if (list[i]) index_.link(host, list[i]->vob, &ItemLinks::slot);
        };
        slots(actor->invSlot);
        slots(actor->tmpSlotList);
#ifdef GOTHICTEST_G1
        for (auto& category : actor->inventory2.inventory) inventory(&category);
#else
        inventory(&actor->inventory2.inventory);
#endif
    } else if (auto* holder = host->CastTo<oCMobItemSlot>()) {
        index_.link(host, holder->insertedItem, &ItemLinks::interaction);
    } else if (auto* chest = host->CastTo<oCMobContainer>()) {
        inventory(&chest->containList);
        if (chest->items && chest->items->contents != &chest->containList) inventory(chest->items->contents);
    }
    // GetModel can initialize visuals. Only examine an existing visual.
    auto* visual = host->GetVisual();
    if (auto* model = visual ? visual->CastTo<zCModel>() : nullptr) {
        auto& attachments = model->attachedVobList;
        for (int i = 0; i < attachments.GetNum(); ++i)
            index_.link(host, attachments[i].vob, &ItemLinks::model);
    }
}

void LiveItems::collect(zCArray<zCVob*>& vobs) {
    if (index_.empty()) return;
    addHost(player);
    for (int i = 0; i < vobs.GetNumInList(); ++i)
        if (vobs[i] != player) addHost(vobs[i]);
}

ItemSample LiveItems::sample(oCItem* item) {
    if (!item || item->GetHomeWorld() != ogame->GetWorld() ||
        !item->globalVobTreeNode || item->globalVobTreeNode->data != item) return {};
    ItemSample result;
    result.facts.claim = itemClaim(item->owner, item->ownerGuild, player->GetInstance(), player->guild);
    result.facts.focusable = item->amount > 0 && !(item->flags & ITM_FLAG_NFOCUS);
    auto* parentNode = item->globalVobTreeNode->parent;
    auto* parent = parentNode ? parentNode->data : nullptr;
    if (parent && !index_.host(item)) addHost(parent);
    result.host = index_.host(item);
    result.facts.place = index_.placement(item);
    if (!result.host) {
        if (item->flags & ITM_FLAG_ACTIVE) result.facts.place = ItemPlace::Equipped;
        else if (!parent || (!parent->CastTo<oCNpc>() && !parent->CastTo<oCMobContainer>() &&
            !parent->CastTo<oCMobItemSlot>())) result.facts.place = ItemPlace::Ground;
    }
    return result;
}

ItemSample inspectWorldItem(oCItem* item) {
    // A standalone inspect/ready is a fresh check, never the scan-time cache.
    auto* world = ogame->GetWorld();
    if (!world || !world->bspTree.bspRoot || !item) return {};
    zCArray<zCVob*> hosts;
    zTBBox3D bounds;
    const auto p = item->GetPositionWorld();
    const zVEC3 extent(hostMargin, hostMargin, hostMargin);
    bounds.mins = p - extent;
    bounds.maxs = p + extent;
    world->bspTree.bspRoot->CollectVobsInBBox3D(hosts, bounds);
    LiveItems links;
    links.track(item);
    links.collect(hosts);
    return links.sample(item);
}

} // namespace gothicTest::GT_VARIANT

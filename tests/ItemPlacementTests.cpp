#include "ItemPlacement.hpp"
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace gothicTest;

void check(bool valid) {
    if (!valid) throw std::runtime_error("Item placement contract violated");
}

void requireBlocked(ItemLinks links, ItemPlace expected) {
    const ItemFacts facts{links.placement(), Claim::Unmarked, true};
    check(facts.place == expected && !facts.available());
    check(facts.attached() == (expected != ItemPlace::Container && expected != ItemPlace::Unknown));
}

void cycle() {
    struct Object { int instance; };
    Object host{7}, item{33}, duplicate{33}, unseen{33};
    ItemIndex<Object> links;
    links.track(&item);
    links.track(&duplicate);
    links.link(&host, &unseen, &ItemLinks::hand);
    links.link(&host, &item, &ItemLinks::stored);
    links.link(&host, &item, &ItemLinks::slot);
    links.link(&host, &item, &ItemLinks::hand);
    links.link(&host, &item, &ItemLinks::model);
    check(links.placement(&item) == ItemPlace::Held && links.host(&item) == &host);
    check(links.placement(&duplicate) == ItemPlace::Unknown && !links.host(&duplicate));
    ItemIndex<Object> afterDrop;
    afterDrop.track(&item);
    check(afterDrop.placement(&item) == ItemPlace::Unknown && !afterDrop.host(&item));
    // At an animation boundary, hand, slot and model may overlap for a tick.
    // The animation can also use only an interaction reference or model node.
    requireBlocked({true, true, true, true, true}, ItemPlace::Held);
    requireBlocked({true, false, false, false, false}, ItemPlace::Held);
    requireBlocked({false, true, false, true, true}, ItemPlace::Equipped);
    requireBlocked({false, false, true, false, false}, ItemPlace::Attached);
    requireBlocked({false, false, false, true, false}, ItemPlace::Attached);
    requireBlocked({false, false, false, false, true}, ItemPlace::Container);
    requireBlocked({}, ItemPlace::Unknown);
    const ItemFacts dropped{ItemPlace::Ground, Claim::Unmarked, true};
    check(dropped.available() && !dropped.attached());
    check(std::string_view(placementName(dropped.place)) == "ground");
    check(!ItemFacts{ItemPlace::Ground, Claim::Unmarked, false}.available());
    check(!ItemFacts{ItemPlace::Ground, itemClaim(7, 0, 5, 2), true}.available());
    check(!ItemFacts{ItemPlace::Ground, itemClaim(0, 7, 5, 2), true}.available());
    check(ItemFacts{ItemPlace::Ground, itemClaim(5, 0, 5, 2), true}.available());
    check(itemClaim(0, 0, 0, 0) == Claim::Unmarked);
    check(itemClaim(-1, -1, 5, 2) == Claim::Unmarked);
    check(itemClaim(7, 2, 5, 2) == Claim::Restricted);
}
}

int main() {
    cycle();
    std::cout << "Item placement and claim checks passed\n";
}

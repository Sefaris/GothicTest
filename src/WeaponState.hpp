#pragma once

namespace gothicTest {

// Equipment moves out of the sheathed slot while drawn. Stay conservative if a
// mod has multiple weapons of the same kind in hand or a transition is underway.
// All pointers refer to this sample only. Do not retain them across engine calls.
template<class Item>
struct WeaponState {
    Item* melee;
    Item* ranged;
    Item* drawn;
    const char* mode;
};

template<class Item>
WeaponState<Item> weaponState(Item* melee, Item* ranged, Item* left, Item* right,
                               int mode, int meleeMask, int rangedMask) noexcept {
    const bool isMelee = mode >= 2 && mode <= 4;
    const bool isRanged = mode == 5 || mode == 6;
    const int mask = isMelee ? meleeMask : isRanged ? rangedMask : 0;
    Item* a = left && (left->mainflag & mask) ? left : nullptr;
    Item* b = right && (right->mainflag & mask) ? right : nullptr;
    Item* drawn = a && b && a != b ? nullptr : a ? a : b;
    return {
        melee ? melee : isMelee ? drawn : nullptr,
        ranged ? ranged : isRanged ? drawn : nullptr,
        drawn,
        mode == 0 ? "sheathed" : mode == 1 ? "fist" : isMelee ? "melee" :
            isRanged ? "ranged" : mode == 7 ? "spell" : "unknown"
    };
}

} // namespace gothicTest

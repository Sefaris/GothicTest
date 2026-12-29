#include "WeaponState.hpp"
#include <iostream>
#include <stdexcept>
#include <string_view>

int main() {
    struct Item { int mainflag; };
    constexpr int melee = 2, ranged = 4;
    Item sword{melee}, second{melee}, bow{ranged}, food{8};
    auto check = [](bool ok) {
        if (!ok) throw std::runtime_error("Weapon state mismatch");
    };
    for (int mode = 0; mode <= 8; ++mode) {
        for (const bool swap : {false, true}) {
            auto* weapon = mode == 5 || mode == 6 ? &bow : &sword;
            auto view = gothicTest::weaponState<Item>(nullptr, nullptr,
                swap ? weapon : &food, swap ? &food : weapon, mode, melee, ranged);
            const bool m = mode >= 2 && mode <= 4, r = mode == 5 || mode == 6;
            check(view.drawn == (m || r ? weapon : nullptr));
            check(view.melee == (m ? &sword : nullptr));
            check(view.ranged == (r ? &bow : nullptr));
            check(std::string_view(view.mode) == (mode == 0 ? "sheathed" : mode == 1 ? "fist" :
                m ? "melee" : r ? "ranged" : mode == 7 ? "spell" : "unknown"));
        }
    }
    const auto putAway = gothicTest::weaponState<Item>(&sword, &bow, nullptr, &food, 0, melee, ranged);
    check(!putAway.drawn && putAway.melee == &sword && putAway.ranged == &bow);
    const auto dual = gothicTest::weaponState<Item>(nullptr, &bow, &sword, &second, 3, melee, ranged);
    check(!dual.melee && !dual.drawn && dual.ranged == &bow);
    const auto changing = gothicTest::weaponState<Item>(&second, &bow, &sword, nullptr, 3, melee, ranged);
    check(changing.melee == &second && changing.drawn == &sword);
    const auto wrong = gothicTest::weaponState<Item>(nullptr, nullptr, &bow, &food, 3, melee, ranged);
    check(!wrong.melee && !wrong.ranged && !wrong.drawn);
    std::cout << "Separate equipped and drawn weapon observations passed\n";
}

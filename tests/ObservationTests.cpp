#include "Observation.hpp"
#include <cassert>

using namespace gothicTest;
int main() {
    struct Mob { int user; } one{13}, two{14}, old{13};
    struct Node { Mob* data; Node* next; } b{&two, nullptr}, a{&one, &b};
    int calls = 0;
    auto owns = [&](Mob* m) { ++calls; return m->user == 13 ? m : nullptr; };
    assert(!confirmedMob(&a, &old, owns) && calls == 0);
    assert(!confirmedMob(&a, static_cast<Mob*>(nullptr), owns) && calls == 0);
    assert(!confirmedMob(&a, &two, owns));
    assert(confirmedMob(&a, &one, owns) == &one);
    one.user = 14;
    two.user = 13;
    assert(!confirmedMob(&a, &one, owns));
    assert(confirmedMob(&a, &two, owns) == &two);
}

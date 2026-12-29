#include "CardQueue.hpp"
#include <cassert>
using namespace std::chrono_literals;

int main() {
    gothicTest::CardQueue q;
    const auto now = gothicTest::CardQueue::Clock::time_point{};
    q.push("@nav navigate ROAD", now);
    q.push("press X", now);
    assert(q.visible(now + 4s).size() == 1);
    for (int i = 0; i < 10; ++i) q.push("wait", now + 5s);
    assert(q.visible(now + 5s).size() == 4);
    q.push("@end navigate completed 6 turns 1 stops ROAD", now + 31s);
    auto& done = q.visible(now + 31s);
    assert(done.size() == 1 && done.front().number == 1 && !done.front().navigation);
    assert(done.front().label == "navigate completed 6 turns 1 stops ROAD");
    assert(q.visible(now + 35s).empty());
    q.push("@nav navigate TARGET", now + 36s);
    assert(q.visible(now + 342s).empty());
}

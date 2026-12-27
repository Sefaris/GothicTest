#pragma once
#include "Engine.hpp"
#include <chrono>
#include <deque>
#include <memory>
#include <string>
#include <vector>
namespace GT_API { class zCView; }
namespace gothicTest::GT_VARIANT {
class CommandCards {
    using Clock = std::chrono::steady_clock;
    struct Card { std::string label; unsigned number; Clock::time_point start; };
    std::deque<Card> cards_;
    unsigned counter_ = 0;
public:
    void push(const std::string& label);
    // Views live only through the render they belong to. No screen pointer
    // survives a load, a menu transition or the end of the Live connection.
    std::vector<std::unique_ptr<GT_API::zCView>> views();
};
}

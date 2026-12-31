#pragma once
#include "Engine.hpp"
#include "CardQueue.hpp"
#include "Labels.hpp"
#include <memory>
#include <string>
#include <vector>
namespace GT_API { class zCView; }
namespace gothicTest::GT_VARIANT {
class CommandCards {
    CardQueue queue_;
    Labels labels_;
public:
    void update(Label label);
    void push(const std::string& label);
    // Views live only through the render they belong to. No screen pointer
    // survives a load, a menu transition or the end of the Live connection.
    std::vector<std::unique_ptr<GT_API::zCView>> views();
};
}

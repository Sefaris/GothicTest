#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"

namespace gothicTest::GT_VARIANT {
const char* tradeMode();
Reply inspectTrade();
void trade(const Command& command);
}

#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"

namespace gothicTest::GT_VARIANT {
Reply inspectMenu();
Reply inspect(const Command& command, int frame);
}

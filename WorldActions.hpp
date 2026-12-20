#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"

namespace gothicTest::GT_VARIANT {
void goToWaypoint(const std::string& name);
void giveItem(const std::string& name, int count);
void equipItem(const std::string& name);
void simulateKill(const std::string& name);
void waitUntil(int minutes);
void place(const Command& command);
float distanceTo(const Command& command);
void faceTarget(const Command& command);
}

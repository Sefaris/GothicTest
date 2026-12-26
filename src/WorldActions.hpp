#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"

namespace gothicTest::GT_VARIANT {
int itemIndex(const std::string& name);
void goToWaypoint(const std::string& name);
void giveItem(const std::string& name, int count);
void equipItem(const std::string& name);
void hitHero(const Command& command);
void simulateHit(const std::string& name, bool monsterOnly);
void takeItem(const std::string& name);
void lootItem(const std::string& name);
void useItem(const std::string& name);
void useMob(const std::string& scheme);
void waitUntil(int minutes);
void place(const Command& command);
float distanceTo(const Command& command);
void faceTarget(const Command& command);
}

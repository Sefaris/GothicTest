#pragma once
#include "Protocol.hpp"
#include "Engine.hpp"
namespace GT_API { class zVEC3; }
namespace gothicTest::GT_VARIANT {
Reply waypointPage(const Command& command, int tick);
bool localAnchor(const GT_API::zVEC3& position);
Reply waypoints(const Command& command);
Reply routeTo(const GT_API::zVEC3& position);
}

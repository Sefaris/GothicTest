#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"
#include <iosfwd>

namespace GT_API { class oCNpc; class zCPolygon; }
namespace gothicTest::GT_VARIANT {
void writeFighter(std::ostream&, GT_API::oCNpc*);
void writeAccess(std::ostream&, const GT_API::zCPolygon*);
Reply rangedState(GT_API::oCNpc* target, bool visible);
}

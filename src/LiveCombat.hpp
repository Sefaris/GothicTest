#pragma once
#include "Engine.hpp"
#include "AttackWindow.hpp"
#include "Protocol.hpp"
#include <iosfwd>

namespace GT_API { class oCNpc; class zCPolygon; }
namespace gothicTest::GT_VARIANT {
void writeFighter(std::ostream&, GT_API::oCNpc*, StrikeCursor&, unsigned& serial, int tick);
void trackStrike(GT_API::oCNpc*, StrikeCursor&, unsigned& serial, int tick);
unsigned attackContact(GT_API::oCNpc*, GT_API::oCNpc*, StrikeCursor&, unsigned& serial, int tick);
bool enteringPrivate(const GT_API::zCPolygon* floor, std::ostream* details = nullptr);
inline void writeAccess(std::ostream& out, const GT_API::zCPolygon* floor) {
    enteringPrivate(floor, &out);
}
Reply rangedState(GT_API::oCNpc* target, bool visible);
}

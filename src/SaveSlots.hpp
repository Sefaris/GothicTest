#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"
namespace GT_API { class oCSavegameInfo; }
namespace gothicTest::GT_VARIANT {
GT_API::oCSavegameInfo* slotInfo(GT_API::CGameManager&, int slot);
Reply listSlots(GT_API::CGameManager&);
std::string writeSlot(GT_API::CGameManager&, int slot, bool overwrite);
}

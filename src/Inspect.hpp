#pragma once
#include "AlphaStats.hpp"
#include "Engine.hpp"
#include "JournalMenu.hpp"
#include "Protocol.hpp"

namespace GT_API { class zCMenuItem; }
namespace gothicTest::GT_VARIANT {
GT_API::zCMenuItem* selectedOption(GT_API::zCMenu& menu);
Reply inspectMenu(GT_API::oCMenu_Log* journal, JournalFocus focus);
AlphaStats readAlphaStats();
void typeConsole(const std::string& utf8);
Reply inspect(const Command& command, int frame, const AlphaStats& alpha);
}

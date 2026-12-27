#pragma once
#include "AlphaStats.hpp"
#include "Engine.hpp"
#include "JournalMenu.hpp"
#include "Protocol.hpp"

namespace GT_API { class zCMenuItem; class zSTRING; class oCNpc; }
namespace gothicTest::GT_VARIANT {
std::string text(GT_API::zSTRING value, bool display = false);
const char* journalStatus(int status);
GT_API::zCMenuItem* selectedOption(GT_API::zCMenu& menu);
Reply inspectMenu(GT_API::oCMenu_Log* journal, JournalFocus focus);
void writeAnimations(std::ostream&, GT_API::oCNpc*);
AlphaStats readAlphaStats();
void typeConsole(const std::string& utf8);
Reply inspect(const Command& command, int frame, const AlphaStats& alpha, bool characterScreenOpen = false);
}

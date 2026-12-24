#pragma once
#include "Engine.hpp"
#include <string>

namespace GT_API { class oCMenu_Log; class zCMenuItemList; }

namespace gothicTest::GT_VARIANT {
enum class JournalFocus { Tabs, List, Content };

struct JournalTab {
    const char* name;
    GT_API::zCMenuItemList* list;
};

JournalTab selectedTab(GT_API::oCMenu_Log& menu);
void populateJournal(GT_API::oCMenu_Log& menu);
void leaveJournal(GT_API::oCMenu_Log& menu, JournalFocus focus);
void navigateJournal(GT_API::oCMenu_Log& menu, JournalFocus& focus, const std::string& key);
}

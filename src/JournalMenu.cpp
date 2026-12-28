#include "JournalMenu.hpp"
#include <stdexcept>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>

HOOKSPACE(JournalCallbacks, GetGameVersion() == GT_VERSION);
namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
// Give the menu (including mod hooks) the original key. Suspend only the
// synchronous inner item Run it actually requests, never the outer IPC loop.
struct PendingItem {
    zCMenuItemList* list;
    zCMenuItemText* viewer;
    bool enterList = false;
    bool read = false;
};
thread_local PendingItem* pending = nullptr;
#ifdef GOTHICTEST_G1
constexpr unsigned long listRun = 0x004D8B50, itemRun = 0x004D45A0;
#else
constexpr unsigned long listRun = 0x004E5D90, itemRun = 0x004E14F0;
#endif
int __fastcall runList(zCMenuItemList*, void*);
auto nativeList = Union::CreateHook(reinterpret_cast<void*>(listRun), &runList, Union::HookType::Hook_Detours);
int __fastcall runList(zCMenuItemList* item, void* edx) {
    if (!pending || pending->list != item) return nativeList(item, edx);
    pending->enterList = true;
    return 0;
}
int __fastcall runItem(zCMenuItem*, void*);
auto nativeItem = Union::CreateHook(reinterpret_cast<void*>(itemRun), &runItem, Union::HookType::Hook_Detours);
int __fastcall runItem(zCMenuItem* item, void* edx) {
    if (!pending || pending->viewer != item) return nativeItem(item, edx);
    pending->read = true;
    return 0;
}
void leaveList(zCMenuItemList& list) {
    list.SetEnableHandleEvent(0);
    list.SetIsActive(0);
    list.Leave();
}

void drawPage(zCMenuItemText& viewer) {
    // DrawMultiline reads m_listLines[m_topLine - 1]. The viewer is one-based,
    // unlike the topic list. Empty entries have no line to draw.
    const int lines = viewer.m_listLines.GetNumInList();
    if (lines == 0) {
        if (viewer.m_pInnerWindow) viewer.m_pInnerWindow->ClrPrintwin();
        return;
    }
    if (viewer.m_topLine < 1 || viewer.m_topLine > lines) viewer.m_topLine = 1;
    viewer.DrawMultiline();
}
} // namespace

JournalTab selectedTab(oCMenu_Log& menu) {
    auto* item = menu.GetActiveItem();
    if (!item) throw std::runtime_error("No journal tab selected");
    const auto& id = item->GetName();
    if (id == "MENU_ITEM_SEL_MISSIONS_ACT" && menu.listItemAct) return {"active", menu.listItemAct};
    if (id == "MENU_ITEM_SEL_MISSIONS_OLD" && menu.listItemOld) return {"completed", menu.listItemOld};
    if (id == "MENU_ITEM_SEL_MISSIONS_FAILED" && menu.listItemFailed) return {"failed", menu.listItemFailed};
    if (id == "MENU_ITEM_SEL_LOG" && menu.listItemLog) return {"notes", menu.listItemLog};
    // Mods can add selectable actions without a native topic list.
    return {"custom", nullptr};
}

void populateJournal(oCMenu_Log& menu) {
    menu.InitForDisplay();
    auto* timer = ogame->GetWorldTimer();
    if (!timer) throw std::runtime_error("World clock unavailable");
    menu.SetDayTime(zSTRING(timer->GetDay() + 1), timer->GetTimeString());
    menu.SetLogTopics(oCLogManager::GetLogManager().m_lstTopics);
    const auto tab = selectedTab(menu);
    menu.SetInfo(menu.GetActiveItem());
    if (tab.list) tab.list->Show();
}

void leaveJournal(oCMenu_Log& menu, JournalFocus focus) {
    if (focus == JournalFocus::Content && menu.contentViewer) menu.contentViewer->Leave();
    for (auto* list : {menu.listItemAct, menu.listItemOld, menu.listItemFailed, menu.listItemLog}) {
        if (list && list->GetEnableHandleEvent()) leaveList(*list);
    }
}

// The engine's list and text Run loops wait for another key. Step the same
// controls individually so the pipe can still service screenshots and ESC.
void navigateJournal(oCMenu_Log& menu, JournalFocus& focus, int key) {
    if (!key) return;
    const bool back = key == KEY_ESCAPE || key == KEY_LEFT || key == MOUSE_BUTTONRIGHT;
    const bool forward = key == KEY_RETURN || key == KEY_RIGHT || key == KEY_NUMPADENTER || key == MOUSE_BUTTONLEFT;
    const auto tab = selectedTab(menu);
    PendingItem request{tab.list, menu.contentViewer};
    struct Restore { PendingItem* old; ~Restore() { pending = old; } } restore{pending};
    pending = &request;
    if (focus == JournalFocus::Tabs) {
        auto* previous = menu.GetActiveItem();
        menu.HandleEvent(key);
        const bool activated = menu.m_exitState == zCMenu::GO;
        if (activated) menu.m_exitState = zCMenu::NONE;
        if (previous != menu.GetActiveItem()) {
            if (tab.list) tab.list->Hide();
            menu.SetInfo(menu.GetActiveItem());
            if (auto* next = selectedTab(menu).list) next->Show();
        } else if (tab.list && (activated || request.enterList) && tab.list->m_list.GetNumInList() > 0) {
            auto& list = *tab.list;
            list.m_bLeaveItem = 0;
            list.Enter();
            list.SetIsActive(1);
            list.SetEnableHandleEvent(1);
            list.SetHandleEventTop();
            list.UpdateContent();
            focus = JournalFocus::List;
        }
        return;
    }

    if (!tab.list) throw std::runtime_error("Journal list unavailable");
    auto& list = *tab.list;
    auto* viewer = menu.contentViewer;
    if (focus == JournalFocus::Content) {
        if (!viewer) throw std::runtime_error("Journal viewer unavailable");
        if (back) {
            viewer->Leave();
            viewer->Hide();
            list.Show();
            focus = JournalFocus::List;
        } else if (!forward) {
            viewer->HandleEvent(key);
            drawPage(*viewer);
        }
    } else {
        auto* previous = menu.GetActiveItem();
        list.HandleEvent(key);
        // Vanilla RIGHT leaves the list's inner Run to show its content.
        // A mod changing the tab takes precedence over that transition.
        if (previous != menu.GetActiveItem() || (!forward && list.m_bLeaveItem) || back) {
            leaveList(list);
            focus = JournalFocus::Tabs;
            if (previous != menu.GetActiveItem()) {
                list.Hide();
                menu.SetInfo(menu.GetActiveItem());
                if (auto* next = selectedTab(menu).list) next->Show();
            }
            return;
        }
        list.m_bLeaveItem = 0;
        list.UpdateContent();
        if (!request.read && !forward) return;
        const int index = list.m_cur_element;
        if (!viewer || index < 0 || index >= list.m_list.GetNumInList())
            throw std::runtime_error("Journal entry unavailable");
        list.Hide();
        viewer->Show();
        viewer->Enter();
        // Reset the cached multiline layout when switching between topics.
        const auto& content = list.m_list[index].content;
        viewer->SetText(content, 1, 0);
        viewer->m_fullText = content;
        viewer->m_unformated = 1;
        viewer->FormatMultiline();
        viewer->m_topLine = 1;
        drawPage(*viewer);
        focus = JournalFocus::Content;
    }
}
} // namespace gothicTest::GT_VARIANT
HOOKSPACE(Global, true);

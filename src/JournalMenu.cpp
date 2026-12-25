#include "JournalMenu.hpp"
#include "Input.hpp"
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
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
    throw std::runtime_error("Unsupported journal tab");
}

void populateJournal(oCMenu_Log& menu) {
    menu.InitForDisplay();
    auto* timer = ogame->GetWorldTimer();
    if (!timer) throw std::runtime_error("World clock unavailable");
    menu.SetDayTime(zSTRING(timer->GetDay() + 1), timer->GetTimeString());
    menu.SetLogTopics(oCLogManager::GetLogManager().m_lstTopics);
    const auto tab = selectedTab(menu);
    menu.SetInfo(menu.GetActiveItem());
    tab.list->Show();
}

void leaveJournal(oCMenu_Log& menu, JournalFocus focus) {
    if (focus == JournalFocus::Content && menu.contentViewer) menu.contentViewer->Leave();
    for (auto* list : {menu.listItemAct, menu.listItemOld, menu.listItemFailed, menu.listItemLog}) {
        if (list && list->GetEnableHandleEvent()) leaveList(*list);
    }
}

// The engine's list and text Run loops wait for another key. Step the same
// controls individually so the pipe can still service screenshots and ESC.
void navigateJournal(oCMenu_Log& menu, JournalFocus& focus, const std::string& key) {
    if (key == "advance") return;
    const bool back = key == "ESC" || key == "LEFT";
    const bool forward = key == "ENTER" || key == "RIGHT";
    const int wheel = menuWheelCode(key);
    auto& list = *selectedTab(menu).list;
    if (focus == JournalFocus::Tabs) {
        if (wheel || key == "UP" || key == "DOWN") {
            list.Hide();
            if (wheel) menu.HandleEvent(wheel);
            else if (key == "UP") menu.PreviousOption();
            else menu.NextOption();
            menu.SetInfo(menu.GetActiveItem());
            selectedTab(menu).list->Show();
        } else if (forward && list.m_list.GetNumInList() > 0) {
            list.Enter();
            list.SetIsActive(1);
            list.SetEnableHandleEvent(1);
            list.SetHandleEventTop();
            list.UpdateContent();
            focus = JournalFocus::List;
        }
        return;
    }

    auto* viewer = menu.contentViewer;
    if (focus == JournalFocus::Content) {
        if (!viewer) throw std::runtime_error("Journal viewer unavailable");
        if (back) {
            viewer->Leave();
            viewer->Hide();
            list.Show();
            focus = JournalFocus::List;
        } else if (wheel || key == "UP" || key == "DOWN") {
            viewer->HandleEvent(wheel ? wheel : keyCode(key));
            drawPage(*viewer);
        }
    } else if (back) {
        leaveList(list);
        focus = JournalFocus::Tabs;
    } else if (wheel || key == "UP" || key == "DOWN") {
        if (wheel) list.HandleEvent(wheel);
        else if (key == "UP") list.JumpToPrevEntry();
        else list.JumpToNextEntry();
        list.UpdateContent();
    } else if (forward) {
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

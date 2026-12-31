#include "SaveSlots.hpp"
#include "SaveEvidence.hpp"
#include "Inspect.hpp"
#include <sstream>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
int limit(CGameManager& manager) {
    if (!manager.savegameManager) throw std::runtime_error("Save manager unavailable");
    return regularSlots(manager.savegameManager->infoList.GetNumInList(), GT_VERSION == Engine_G1);
}

SaveEvidence evidence(oCSavegameInfo& entry) {
    if (!zoptions) throw std::runtime_error("Save path unavailable");
    try {
        const auto& folder = zoptions->GetDirString(DIR_SAVEGAMES);
        if (!folder.Length()) throw std::runtime_error("Save directory not configured");
        std::filesystem::path root(folder.ToChar());
        // Paths.d uses game-root-relative paths, including a leading slash.
        // The current working directory changes during the game's file I/O.
        if (!root.is_absolute()) {
            if (!zFILE::s_rootDirString.Length() || root.has_root_name())
                throw std::runtime_error("Invalid save root");
            root = std::filesystem::path(zFILE::s_rootDirString.ToChar()) / root.relative_path();
        }
        if (!root.is_absolute()) throw std::runtime_error("Save root not absolute");
        if (!std::filesystem::is_directory(root)) throw std::runtime_error("Save directory missing");
        const auto dir = root / ("savegame" + std::to_string(entry.m_SlotNr));
        const auto attrs = GetFileAttributesW(dir.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
            throw std::runtime_error("Linked save slot unsupported");
        return inspectSave(dir, entry.DoesSavegameExist() != 0, entry.m_Name.Length() ? entry.m_Name.ToChar() : "");
    } catch (const std::filesystem::filesystem_error&) {
        throw std::runtime_error("Could not verify save directory");
    }
}

std::string describe(oCSavegameInfo& entry, const SaveEvidence& disk) {
    std::ostringstream out;
    out << std::boolalpha << "{\"slot\":" << entry.m_SlotNr << ",\"occupied\":" << disk.occupied()
        << ",\"consistent\":" << disk.consistent() << ",\"revision\":"
        << (disk.revision.empty() ? "null" : quote(disk.revision));
    if (disk.cached) {
        out << ",\"title\":" << text(entry.m_Name, true) << ",\"world\":" << text(entry.m_WorldName)
            << ",\"day\":" << entry.m_TimeDay << ",\"hour\":" << entry.m_TimeHour
            << ",\"minute\":" << entry.m_TimeMin << ",\"savedAt\":" << text(entry.m_SaveDate)
            << ",\"playTimeSeconds\":" << entry.m_PlayTimeSeconds
            << ",\"compatible\":" << !entry.m_notCompatible;
    }
    return out.str() + "}";
}
}

oCSavegameInfo* slotInfo(CGameManager& manager, int slot) {
    const auto last = limit(manager);
    if (slot < 1 || slot > last)
        throw std::invalid_argument("Save slot unavailable in this game. Last slot: " + std::to_string(last));
    auto* entry = manager.savegameManager->GetSavegame(slot);
    if (!entry || entry->m_SlotNr != slot) throw std::runtime_error("Save slot unavailable");
    return entry;
}

Reply listSlots(CGameManager& manager) {
    std::string result = "[";
    const int last = limit(manager);
    for (int slot = 1; slot <= last; ++slot) {
        auto* entry = slotInfo(manager, slot);
        if (slot > 1) result += ',';
        result += describe(*entry, evidence(*entry));
    }
    return {result + "]"};
}

std::string writeSlot(CGameManager& manager, int slot, bool overwrite) {
    auto* entry = slotInfo(manager, slot);
    const auto before = evidence(*entry);
    before.requireWrite(overwrite);
    const zSTRING title(zSTRING("GothicTest slot ") + zSTRING(slot));
    const zSTRING original(entry->m_Name);
    if (manager.menu_save_savegame) manager.menu_save_savegame->m_selSlot = slot;
    entry->m_Name = title;
    manager.Write_Savegame(slot);
    // Write_Savegame returns void and may replace the cached object.
    auto* saved = slotInfo(manager, slot);
    const auto after = evidence(*saved);
    if (!after.cached || !after.consistent() || after.revision == before.revision ||
        !(saved->m_Name == title) || saved->m_notCompatible) {
        if (entry == saved && !after.consistent()) saved->m_Name = original;
        throw std::runtime_error("Save not confirmed by manager and files. Inspect slot before retry");
    }
    return describe(*saved, after);
}
}

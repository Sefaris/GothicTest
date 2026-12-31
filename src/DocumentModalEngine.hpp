#pragma once
#include "DocumentModal.hpp"
#include "Engine.hpp"
#include <cstring>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
// Existing registered callbacks only. Never call GetDocumentManager() (lazy constructor).
// Vtable/slot pairs verified against stock x86 engine images and SDK HandleEvent.
#ifdef GOTHICTEST_G1
inline constexpr std::uintptr_t managerDocTable = 0x007DF390u, managerDocHandler = 0x00724D30u;
inline constexpr std::uintptr_t legacyDocTable = 0x007DCB8Cu, legacyDocHandler = 0x00634770u;
#else
inline constexpr std::uintptr_t managerDocTable = 0x0083B69Cu, managerDocHandler = 0x0065F450u;
inline constexpr std::uintptr_t legacyDocTable = 0x0083C218u, legacyDocHandler = 0x006BE330u;
#endif
inline bool documentTableMatches(std::uintptr_t table, std::uintptr_t handler) noexcept {
    auto* image = GetModuleHandleW(nullptr);
    if (reinterpret_cast<std::uintptr_t>(image) != 0x00400000u) return false;
    MEMORY_BASIC_INFORMATION region{};
    if (VirtualQuery(reinterpret_cast<const void*>(table), &region, sizeof region) != sizeof region ||
        region.AllocationBase != image || region.State != MEM_COMMIT ||
        (region.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    const auto protection = region.Protect & 0xFFu;
    if (protection != PAGE_READONLY && protection != PAGE_READWRITE && protection != PAGE_WRITECOPY &&
        protection != PAGE_EXECUTE_READ && protection != PAGE_EXECUTE_READWRITE && protection != PAGE_EXECUTE_WRITECOPY) return false;
    const auto base = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
    if (table < base || region.RegionSize < sizeof(std::uintptr_t) ||
        table - base > region.RegionSize - sizeof(std::uintptr_t)) return false;
    std::uintptr_t actual = 0;
    std::memcpy(&actual, reinterpret_cast<const void*>(table), sizeof actual);
    return actual == handler;
}
inline DocumentObservation observeDocument() noexcept {
    using namespace GT_API;
    DocumentObservation result;
    if (!documentTableMatches(managerDocTable, managerDocHandler) ||
        !documentTableMatches(legacyDocTable, legacyDocHandler)) return result;
    result.supported = true;
    auto* node = zCInputCallback::inputList.next;
    for (unsigned index = 0; node && index < 128; node = node->next, ++index) {
        auto* callback = node->data;
        if (!callback) continue;
        std::uintptr_t table = 0;
        std::memcpy(&table, callback, sizeof table);
        if (table != managerDocTable && table != legacyDocTable) continue;
        if (result.open) { result.top = false; result.content = nullptr; continue; }
        result.open = true;
        result.top = index == 0;
        result.owner = callback;
        result.kind = table == managerDocTable ? DocumentKind::Manager : DocumentKind::Legacy;
        if (result.kind == DocumentKind::Legacy) result.content = callback;
        else {
            // Single registered document owner and single live document identity. A
            // non-top/ambiguous document still blocks save, but cannot be closed here.
            auto* manager = static_cast<oCDocumentManager*>(callback);
            auto* list = manager->ListDocuments;
            if (manager->DlgDocumentMain && list && list->next && !list->next->next)
                result.content = list->next->data;
        }
    }
    if (node) { if (!result.open) result.supported = false; result.top = false; }
    return result;
}
inline const char* documentKindName(DocumentKind kind) noexcept {
    return kind == DocumentKind::Manager ? "manager" : kind == DocumentKind::Legacy ? "legacy" : nullptr;
}
}
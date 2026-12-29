#include "LiveStory.hpp"
#include "Inspect.hpp"
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
std::string value(const std::string& name) {
    const auto bracket = name.find('[');
    const auto key = name.substr(0, bracket);
    if (key.empty() || key.size() > 96 ||
        key.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string::npos)
        throw std::invalid_argument("Invalid flag identifier");
    const int index = parser->GetIndex(zSTRING(key.c_str()));
    auto* symbol = index >= 0 ? parser->GetSymbol(index) : nullptr;
    if (!symbol || symbol->parent || symbol->HasFlag(zPAR_FLAG_CLASSVAR) ||
        symbol->HasFlag(zPAR_FLAG_EXTERNAL)) return "null";
    if (symbol->type == zPAR_TYPE_INT) {
        // Reuse the test reader, including its type and index checks. Never
        // accept a command verb or an expression from a Live client.
        try {
            if (bracket == std::string::npos)
                return inspect({Action::Global, key}, 0, {}).json;
            if (name.back() != ']') return "null";
            const auto element = name.substr(bracket + 1, name.size() - bracket - 2);
            const auto command = parse("globalat " + key + " " + element);
            return inspect(command, 0, {}).json;
        } catch (const std::invalid_argument&) {
            return "null";
        }
    }
    if (bracket != std::string::npos || symbol->ele != 1) return "null";
    if (symbol->type == zPAR_TYPE_STRING) {
        zSTRING result;
        symbol->GetValue(result, 0);
        return result.Length() <= 512 ? text(result, true) : "null";
    }
    if (symbol->type == zPAR_TYPE_FLOAT) {
        float result;
        symbol->GetValue(result, 0);
        if (!std::isfinite(result)) return "null";
        std::ostringstream out;
        out.precision(9);
        out << result;
        return out.str();
    }
    return "null";
}
}

Reply readFlags(const std::string& names) {
    std::istringstream input(names);
    std::string name;
    std::ostringstream out;
    out << '[';
    int count = 0;
    while (std::getline(input, name, ',')) {
        if (++count > 24) throw std::invalid_argument("Too many flags");
        out << (count == 1 ? "" : ",") << value(name);
    }
    out << ']';
    return {out.str()};
}

std::string scriptName(int index) {
    if (index <= 0 || index >= parser->symtab.GetNumInList()) return "null";
    auto* symbol = parser->GetSymbol(index);
    return symbol && symbol->type == zPAR_TYPE_FUNC ? text(symbol->name) : "null";
}

Reply readInfos(oCNpc* npc) {
    auto* manager = ogame->GetInfoManager();
    if (!manager || !npc) throw std::runtime_error("Dialogue records unavailable");
    // Never call GetInfo, Check, InfoConditions or Info. Reading the existing
    // records describes knowledge, not what the NPC would offer right now.
    std::ostringstream out;
    out << std::boolalpha << "{\"instance\":" << text(npc->GetInstanceName())
        << ",\"name\":" << text(npc->GetName(0), true) << ",\"infos\":[";
    const int instance = npc->GetInstance();
    int count = 0;
    for (auto it = manager->infoList.next; it; it = it->next) {
        auto* entry = it->data;
        if (!entry || entry->pd.npc != instance) continue;
        if (++count > 256) break;
        out << (count == 1 ? "" : ",") << "{\"id\":" << text(entry->name)
            << ",\"known\":" << bool(entry->told)
            << ",\"condition\":" << scriptName(entry->pd.conditions)
            << ",\"information\":" << scriptName(entry->pd.information) << '}';
    }
    out << "],\"truncated\":" << (count > 256) << '}';
    return {out.str()};
}

Reply LiveJournal::read(const std::string& query, bool full) {
    const bool active = query.empty();
    const bool list = active || query == "all";
    const bool byId = query.rfind("quest:", 0) == 0;
    zSTRING title;
    if (!list && !byId) {
        const int index = parser->GetIndex(zSTRING(query.c_str()));
        auto* symbol = index >= 0 ? parser->GetSymbol(index) : nullptr;
        if (!symbol || symbol->type != zPAR_TYPE_STRING || symbol->ele != 1 ||
            symbol->parent || symbol->HasFlag(zPAR_FLAG_CLASSVAR) || symbol->HasFlag(zPAR_FLAG_EXTERNAL))
            return {"null"};
        symbol->GetValue(title, 0);
    }
    std::ostringstream out;
    if (list) out << '[';
    bool first = true;
    for (auto it = oCLogManager::GetLogManager().m_lstTopics.next; it; it = it->next) {
        const auto* topic = it->data;
        if (!topic) continue;
        const bool note = topic->m_enuSection == oCLogTopic::zELogSection_Notes;
        if (active && (note || topic->m_enuStatus != oCLogTopic::zELogTopicStatus_Running)) continue;
        // The engine stores titles and sections, without a Daedalus quest ID.
        // Keep IDs stable when another topic is inserted at the head.
        const auto key = std::string(note ? "n" : "m") + topic->m_strDescription.ToChar();
        auto& serial = topics_[key];
        if (!serial) serial = ++serial_;
        const auto id = "quest:" + std::to_string(serial);
        if (!list && (byId ? id != query : topic->m_strDescription != title)) continue;
        if (!list && !first) throw std::runtime_error("Ambiguous journal topic");
        const auto* entry = topic->m_lstEntries.next;
        out << (first ? "" : ",") << "{\"id\":" << quote(id)
            << ",\"title\":" << text(topic->m_strDescription, true)
            << ",\"section\":" << quote(note ? "note" : "mission")
            << ",\"status\":" << quote(journalStatus(topic->m_enuStatus))
            << ",\"latest\":" << (entry && entry->data ? text(entry->data->m_strDescription, true) : "null");
        if (!list || full) {
            out << ",\"entries\":[";
            bool comma = false;
            for (; entry; entry = entry->next) {
                if (!entry->data) continue;
                out << (comma ? "," : "") << text(entry->data->m_strDescription, true);
                comma = true;
            }
            out << ']';
        }
        out << '}';
        first = false;
    }
    if (list) out << ']';
    else if (first) return {"null"};
    return {out.str()};
}
}

#include "LiveInteraction.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include "LiveStory.hpp"
#include "LiveWorld.hpp"
#include "WorldActions.hpp"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
zCCSCutsceneContext* outputUnit(oCNpc* actor) {
    auto* cs = ogame->GetWorld()->csPlayer;
    auto* unit = cs && actor ? cs->GetStartedCutscene(actor) : nullptr;
    return unit && unit->IsOutputUnit() ? unit : nullptr;
}

// Gothic stores the text lines in reverse insertion order. The view can
// retain the previous subtitle while the next animation starts.
std::string subtitle(oCNpc* npc) {
    auto* view = ogame->array_view[oCGame::GAME_VIEW_CONVERSATION];
    std::vector<zCViewText*> lines;
    zSTRING line;
    if (view) {
        for (auto it = view->textLines.next; it; it = it->next) {
            if (!it->data || !it->data->text.Length()) continue;
            lines.push_back(it->data);
        }
    }
    std::stable_sort(lines.begin(), lines.end(), [](auto* a, auto* b) { return a->posy < b->posy; });
    for (auto* part : lines) {
        if (lines.size() > 1 && npc && part == lines.front() && part->text == npc->GetName(0)) continue;
        if (line.Length() && line.ToChar()[line.Length()-1] != ' ') line += " ";
        line += part->text;
    }
    return line.Length() ? text(line, true) : "null";
}

bool equipment(oCItem* item) {
    return item->mainflag == ITM_CAT_NF || item->mainflag == ITM_CAT_FF ||
        item->mainflag == ITM_CAT_ARMOR || item->mainflag == ITM_CAT_MAGIC;
}

// Observe changes between owner reads, even if the original menu returns.
// Only inspect the current view and existing records. Never evaluate scripts.
std::string menuSignature(std::vector<std::string>* labels = nullptr) {
    auto& d = oCInformationManager::GetInformationManager();
    auto& lines = d.DlgChoice->ListTextLines;
    if (d.DlgChoice->Choices > lines.GetNum()) return {};
    std::string signature = std::to_string(int(d.Mode)) + ":";
    if (d.Info) {
        signature += text(d.Info->name);
        if (d.Mode == oCInformationManager::INFO_MGR_MODE_CHOICE) {
            for (auto node = d.Info->listChoices.next; node; node = node->next) {
                if (node->data) signature += text(node->data->Text) + ":" + std::to_string(node->data->Function);
            }
        }
    }
    signature += "|";
    for (int i = 0; i < d.DlgChoice->Choices; ++i) {
        if (!lines[i]) return {};
        const auto label = text(lines[i]->Text, true);
        signature += label;
        if (labels) labels->push_back(label);
    }
    return signature;
}
}

void LiveInteraction::frame() {
    if (!inDialogue()) return reset();
    const bool waiting = selecting();
    if (!waiting || (!previousChoices_.empty() && menuSignature() != previousChoices_))
        previousChoices_.clear();
    // On the first frame of an output unit the view still holds the previous
    // actor's text. Compare identities only, never retain a live engine object.
    auto* unit = waiting ? nullptr : outputUnit(oCInformationManager::GetInformationManager().Npc);
    if (!waiting && !unit) unit = outputUnit(player);
    subtitleReady_ = unit && lastUnit_ == unit;
    lastUnit_ = unit;
}

Reply LiveInteraction::dialog(const std::string& npc, const std::string& choice, unsigned requiredGeneration) {
    if (!inDialogue()) {
        reset();
        if (!choice.empty()) throw std::runtime_error("No active dialogue");
        return {"null"};
    }
    auto& d = oCInformationManager::GetInformationManager();
    const bool waiting = selecting();
    const auto phase = d.Mode == oCInformationManager::INFO_MGR_MODE_TRADE ? "trade" :
        waiting ? "choice" : d.IsWaitingForEnd ? "ending" : "speech";
    std::ostringstream out;
    out << "{\"npc\":" << npc << ",\"name\":" << (d.Npc ? text(d.Npc->GetName(0), true) : "null");
    if (!requiredGeneration) {
        auto* speaker = waiting ? nullptr : outputUnit(d.Npc) ? d.Npc : outputUnit(player) ? player : nullptr;
        out << ",\"instance\":" << (d.Npc ? text(d.Npc->GetInstanceName()) : "null")
            << ",\"line\":" << (speaker && subtitleReady_ ? subtitle(speaker) : "null")
            << ",\"speaker\":" << (speaker ? text(speaker->GetInstanceName()) : "null")
            << std::boolalpha << ",\"voiceActive\":{\"npc\":" << bool(d.Npc && d.Npc->IsVoiceActive())
            << ",\"hero\":" << bool(player->IsVoiceActive()) << '}'
            << ",\"info\":" << (d.Info ? text(d.Info->name) : "null")
            << ",\"information\":" << (d.Info ? scriptName(d.Info->pd.information) : "null")
            << ",\"condition\":" << (d.Info ? scriptName(d.Info->pd.conditions) : "null");
    }
    out << ",\"phase\":" << quote(phase) << ",\"options\":[";
    std::vector<std::string> labels;
    const auto signature = waiting ? menuSignature(&labels) : std::string{};
    if (!waiting || signature.empty()) previousChoices_.clear();
    if (waiting && signature.empty()) throw std::runtime_error("Dialogue is changing");
    if (waiting && (npc != previousNpc_ || signature != previousChoices_)) {
        ++generation_;
        previousNpc_ = npc;
        previousChoices_ = signature;
    }
    // The choice view stores text, not the C_INFO index. Accept only unique
    // matches for this NPC in the raw game encoding. Never evaluate conditions.
    std::unordered_map<std::string, oCInfo*> topics;
    if (!requiredGeneration && waiting && d.Npc && d.Mode == oCInformationManager::INFO_MGR_MODE_INFO) {
        const auto instance = d.Npc->GetInstance();
        if (auto* manager = ogame->GetInfoManager()) {
            for (auto node = manager->infoList.next; node; node = node->next) {
                auto* item = node->data;
                if (!item || item->pd.npc != instance || !item->pd.description.Length()) continue;
                auto match = topics.emplace(item->pd.description.ToChar(), item);
                if (!match.second) match.first->second = nullptr;
            }
        }
    }
    for (size_t i = 0; i < labels.size(); ++i) {
        const auto id = "choice:" + std::to_string(generation_) + ":" + std::to_string(i + 1);
        if (requiredGeneration && choice != id) {
            out << (i ? "," : "") << "{\"id\":" << quote(id) << ",\"label\":" << labels[i] << '}';
            continue;
        }
        const std::string raw = d.DlgChoice->ListTextLines[int(i)]->Text.ToChar();
        std::string info = "null";
        std::string script = "null";
        if (!requiredGeneration && d.Mode == oCInformationManager::INFO_MGR_MODE_CHOICE && d.Info) {
            info = text(d.Info->name);
            bool matched = false;
            for (auto node = d.Info->listChoices.next; node; node = node->next) {
                if (!node->data || raw != node->data->Text.ToChar()) continue;
                if (matched) { script = "null"; break; }
                matched = true;
                script = scriptName(node->data->Function);
            }
        } else if (auto match = topics.find(raw); match != topics.end() && match->second) {
            info = text(match->second->name);
            script = scriptName(match->second->pd.information);
        }
        if (choice == id) {
            const auto selected = "{\"npc\":" + npc + ",\"id\":" + quote(id) +
                ",\"label\":" + labels[i] + ",\"script\":" + script +
                ",\"info\":" + info + "}";
            auto* view = d.DlgChoice;
            auto* partner = d.Npc;
            view->Select(int(i));
            if (requiredGeneration && (requiredGeneration != LiveWorld::generation() || !selecting() ||
                d.DlgChoice != view || d.Npc != partner || view->ChoiceSelected != int(i) ||
                menuSignature() != signature))
                throw std::runtime_error("Dialogue selection changed");
            const int handled = view->HandleEvent(KEY_RETURN);
            if (requiredGeneration && !handled) {
                reset();
                throw std::runtime_error("Dialogue Enter unconfirmed");
            }
            lastPartner_ = npc;
            lastChoice_ = selected;
            reset();
            return {"true"};
        }
        out << (i ? "," : "") << "{\"id\":" << quote(id) << ",\"label\":" << labels[i]
            << ",\"info\":" << info << ",\"script\":" << script << '}';
    }
    if (!choice.empty()) throw std::runtime_error("Dialogue option expired or unavailable");
    out << "],\"snapshot\":" << (waiting ? std::to_string(generation_) : "null") << '}';
    return {out.str()};
}

Reply LiveInteraction::skip() {
    auto& d = oCInformationManager::GetInformationManager();
    if (!inDialogue() || d.IsWaitingForSelection || !d.Npc ||
        d.Mode == oCInformationManager::INFO_MGR_MODE_TRADE) return {"false"};
    auto* cs = ogame->GetWorld()->csPlayer;
    if (!cs) return {"false"};
    // Stop only the current speaker. Never issue Escape, select a reply or
    // drain the other participant's queued lines.
    for (auto* actor : {d.Npc, player}) {
        if (!outputUnit(actor)) continue;
        if (cs->StopAllOutputUnits(actor)) {
            actor->StopAllVoices();
            reset();
            // The next output unit can start one frame before it prints.
            // Do not attribute the previous subtitle to its new speaker.
            if (auto* view = ogame->array_view[oCGame::GAME_VIEW_CONVERSATION])
                view->ClrPrintwin();
            return {"true"};
        }
    }
    return {"false"};
}

Reply liveInventory(const Command& command) {
    if (command.name != "inventory") {
        if (inDialogue() || player->IsDead() || player->IsUnconscious() ||
            player->GetInteractMob() || player->GetWeaponMode() != NPC_WEAPON_NONE)
            throw std::runtime_error("Item use requires a free, living hero with weapons put away");
        const auto& name = command.keys.at(0);
        auto* item = player->inventory2.IsIn(itemIndex(name), 1);
        if (!item || item->amount <= 0) throw std::runtime_error("Item not in inventory");
        if (command.name == "equip") {
            if (!equipment(item)) throw std::runtime_error("Not equipment");
            if (item->HasFlag(ITM_FLAG_ACTIVE)) return {"true"};
        }
        useItem(name);
        return {"true"};
    }
    auto& inventory = player->inventory2;
    // After a load the list can contain only equipped items. Materialize
    // stored stacks just as the inventory view does before enumerating.
    inventory.UnpackAllItems();
    std::ostringstream out;
    out << '[' << std::boolalpha;
    bool first = true;
    const auto append = [&](zCListSort<oCItem>& list) {
        for (auto it = list.next; it; it = it->next) {
            auto* item = it->data;
            if (!item || item->amount <= 0) continue;
            if (!first) out << ',';
            first = false;
            const auto instance = text(item->GetInstanceName());
            out << "{\"id\":" << instance << ",\"instance\":" << instance
                << ",\"name\":" << text(item->GetName(0), true) << ",\"amount\":" << item->amount
                << ",\"equipped\":" << bool(item->HasFlag(ITM_FLAG_ACTIVE))
                << ",\"equipment\":" << equipment(item) << ",\"requirements\":[";
            bool comma = false;
            for (int i = 0; i < ITM_COND_MAX; ++i) {
                if (item->cond_value[i] <= 0) continue;
                out << (comma ? "," : "") << "{\"attribute\":" << item->cond_atr[i]
                    << ",\"value\":" << item->cond_value[i] << '}';
                comma = true;
            }
            out << "]}";
        }
    };
#ifdef GOTHICTEST_G1
    for (auto& list : inventory.inventory) append(list);
#else
    append(inventory.inventory);
#endif
    out << ']';
    return {out.str()};
}

}

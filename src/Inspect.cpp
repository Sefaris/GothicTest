#include "Inspect.hpp"
#include "GameEncoding.hpp"
#include "DxCapture.hpp"
#include "Dialogue.hpp"
#include "Trade.hpp"
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {

// The game may use a different code page from the Windows installation.
unsigned gameCodePage() {
    char language[3]{};
    if (GetEnvironmentVariableA("GOTHIC_TEST_LANGUAGE", language, sizeof language) != 2) return CP_ACP;
    return codePage(language);
}

std::string text(zSTRING value) {
    if (!value.Length()) return "\"\"";
    static const unsigned encoding = gameCodePage();
    const auto size = MultiByteToWideChar(encoding, 0, value.ToChar(), value.Length(), nullptr, 0);
    std::wstring chars(size, 0);
    MultiByteToWideChar(encoding, 0, value.ToChar(), value.Length(), chars.data(), size);
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, chars.data(), size, nullptr, 0, nullptr, nullptr);
    std::string utf8(bytes, 0);
    WideCharToMultiByte(CP_UTF8, 0, chars.data(), size, utf8.data(), bytes, nullptr, nullptr);
    return quote(utf8);
}

// Resolve on every query. Neither a VOB nor a morph channel survives a world load.
void inspectVob(std::ostream& out, const std::string& name) {
    auto* vob = ogame->GetWorld()->SearchVobByName(zSTRING(name.c_str()));
    if (!vob) {
        out << "null";
        return;
    }
    auto* visual = vob->GetVisual();
    auto* morph = visual ? visual->CastTo<zCMorphMesh>() : nullptr;
    auto* channel = morph && morph->aniChannels.GetNumInList() ? morph->aniChannels[0] : nullptr;
    out << "{\"visual\":" << (visual ? text(visual->GetVisualName()) : "null")
        << ",\"showVisual\":" << bool(vob->showVisual);
    if (channel && channel->ani) {
        out << ",\"animation\":" << text(channel->ani->aniName)
            << ",\"frame\":" << channel->actFrame;
    } else {
        out << ",\"animation\":null,\"frame\":null";
    }
    out << '}';
}

void journal(std::ostream& out, const std::string& symbol) {
    zSTRING requested;
    if (!symbol.empty()) {
        const auto id = parser->GetIndex(zSTRING(symbol.c_str()));
        auto value = id >= 0 ? parser->GetSymbol(id) : nullptr;
        if (!value || value->type != zPAR_TYPE_STRING || value->ele != 1 || value->HasFlag(zPAR_FLAG_CLASSVAR))
            throw std::invalid_argument("Expected a journal title string: " + symbol);
        value->GetValue(requested, 0);
    }
    // Read the engine's live mission log, without opening the log screen.
    static const char* statuses[] = { "free", "running", "success", "failed", "obsolete" };
    auto& log = oCLogManager::GetLogManager();
    out << '[';
    bool first = true;
    for (auto node = log.m_lstTopics.next; node; node = node->next) {
        auto topic = node->data;
        if (!topic || (!symbol.empty() && topic->m_strDescription != requested)) continue;
        if (!first) out << ',';
        first = false;
        const int status = topic->m_enuStatus;
        out << "{\"title\":" << text(topic->m_strDescription)
            << ",\"section\":\"" << (topic->m_enuSection == oCLogTopic::zELogSection_Notes ? "note" : "mission")
            << "\",\"status\":\"" << (status >= 0 && status < 5 ? statuses[status] : "unknown")
            << "\",\"entries\":[";
        bool firstEntry = true;
        for (auto it = topic->m_lstEntries.next; it; it = it->next) {
            if (!it->data) continue;
            if (!firstEntry) out << ',';
            firstEntry = false;
            out << text(it->data->m_strDescription);
        }
        out << "]}";
    }
    out << ']';
}

void direction(std::ostream& out, zCVob* vob) {
    if (!vob) { out << "null"; return; }
    const auto at = vob->GetAtVectorWorld();
    out << "{\"x\":" << at.n[0] << ",\"y\":" << at.n[1] << ",\"z\":" << at.n[2] << '}';
}

void animations(std::ostream& out, oCNpc* npc) {
    // Inspect only the current visual. Do not initialize a distant NPC's model.
    auto* visual = npc->GetVisual();
    auto* model = visual ? visual->CastTo<zCModel>() : nullptr;
    out << '[';
    bool first = true;
    if (model) {
        for (int i = 0; i < model->numActiveAnis && i < zMDL_MAX_ANIS_PARALLEL; ++i) {
            const auto* channel = model->aniChannels[i];
            const auto* ani = channel ? channel->protoAni : nullptr;
            if (!ani || !std::isfinite(channel->actFrame)) continue;
            if (!first) out << ',';
            first = false;
            out << "{\"name\":" << text(ani->GetAniName()) << ",\"layer\":" << ani->layer
                << ",\"frame\":" << channel->actFrame << ",\"frameCount\":" << ani->numFrames << '}';
        }
    }
    out << ']';
}

oCItem* asItem(oCVob* vob) {
    return vob ? vob->CastTo<oCItem>() : nullptr;
}

std::string itemName(oCItem* item) {
    return item ? text(item->GetInstanceName()) : "null";
}

void itemSlots(std::ostream& out, oCNpc* npc) {
    // Include empty slots so tests can distinguish them from absent mounts.
    out << '{';
    bool first = true;
    for (int i = 0; i < npc->invSlot.GetNum(); ++i) {
        auto* slot = npc->invSlot[i];
        if (!slot || !slot->name.Length()) continue;
        if (!first) out << ',';
        first = false;
        out << text(slot->name) << ':' << itemName(asItem(slot->vob));
    }
    out << '}';
}

void stats(std::ostream& out, oCNpc* npc) {
    auto p = npc->GetPositionWorld();
    out << "{\"hp\":" << npc->attribute[NPC_ATR_HITPOINTS]
        << ",\"maxHp\":" << npc->attribute[NPC_ATR_HITPOINTSMAX]
        << ",\"mana\":" << npc->attribute[NPC_ATR_MANA]
        << ",\"maxMana\":" << npc->attribute[NPC_ATR_MANAMAX]
        << ",\"guild\":" << npc->guild << ",\"level\":" << npc->level
        << ",\"x\":" << p.n[0] << ",\"y\":" << p.n[1] << ",\"z\":" << p.n[2]
        << ",\"xp\":" << npc->experience_points
        << ",\"lp\":" << npc->learn_points
        << ",\"strength\":" << npc->attribute[NPC_ATR_STRENGTH]
        << ",\"dexterity\":" << npc->attribute[NPC_ATR_DEXTERITY]
#ifdef GOTHICTEST_G1
        << ",\"oneHanded\":" << npc->GetTalentValue(oCNpcTalent::NPC_TAL_1H)
        << ",\"twoHanded\":" << npc->GetTalentValue(oCNpcTalent::NPC_TAL_2H)
        << ",\"bow\":" << npc->GetTalentValue(oCNpcTalent::NPC_TAL_BOW)
        << ",\"crossbow\":" << npc->GetTalentValue(oCNpcTalent::NPC_TAL_CROSSBOW)
#else
        << ",\"oneHanded\":" << npc->GetHitChance(NPC_HITCHANCE_1H)
        << ",\"twoHanded\":" << npc->GetHitChance(NPC_HITCHANCE_2H)
        << ",\"bow\":" << npc->GetHitChance(NPC_HITCHANCE_BOW)
        << ",\"crossbow\":" << npc->GetHitChance(NPC_HITCHANCE_CROSSBOW)
#endif
        << ",\"active\":" << (npc->GetHomeWorld() == ogame->GetWorld())
        << ",\"swimming\":" << (npc->GetBodyState() == BS_SWIM)
        << ",\"bodyState\":" << npc->GetBodyState()
        << ",\"showVisual\":" << bool(npc->showVisual)
        << ",\"castDynShadow\":" << int(npc->castDynShadow)
        << ",\"direction\":";
    direction(out, npc);
    out << ",\"animations\":";
    animations(out, npc);
    out << ",\"slots\":";
    itemSlots(out, npc);
    if (npc == player) {
        auto* left = asItem(player->GetLeftHand());
        auto* right = asItem(player->GetRightHand());
        const int mode = player->GetWeaponMode();
        auto* ranged = player->GetEquippedRangedWeapon();
        // Drawing a bow or crossbow leaves its equipment slot empty.
        if (!ranged && (mode == NPC_WEAPON_BOW || mode == NPC_WEAPON_CBOW)) {
            if (left && (left->mainflag & ITM_CAT_FF)) ranged = left;
            else if (right && (right->mainflag & ITM_CAT_FF)) ranged = right;
        }
        out << ",\"melee\":" << itemName(player->GetEquippedMeleeWeapon())
            << ",\"ranged\":" << itemName(ranged)
            << ",\"leftHand\":" << itemName(left)
            << ",\"rightHand\":" << itemName(right)
            << ",\"weaponMode\":" << mode
            << ",\"armor\":" << itemName(player->GetEquippedArmor());
    }
    {
        out << ",\"aivar\":[";
        bool first = true;
        for (int value : npc->aiscriptvars) {
            if (!first) out << ',';
            out << value;
            first = false;
        }
        out << ']';
    }
    out << '}';
}

// Plugins can draw timed text in nested zCView instances. Read the attached
// views between frames and keep no pointers across loads.
void hud(std::ostream& out, zCView* view, int& count, int depth = 0) {
    if (!view || depth > 12) return;
    for (auto node = view->textLines.next; node && count < 128; node = node->next) {
        if (node->data && node->data->text.Length()) {
            if (count++) out << ',';
            out << text(node->data->text);
        }
    }
    for (auto child = view->childs.root; child && count < 128; child = child->next)
        hud(out, child, count, depth + 1);
}

void state(std::ostream& out, int frame, const AlphaStats& alpha) {
    int day, hour, minute;
    ogame->GetTime(day, hour, minute);
    auto focus = player->GetFocusNpc();
    auto& d = oCInformationManager::GetInformationManager();
    out << "{\"frame\":" << frame << ",\"world\":" << text(ogame->GetGameWorld()->worldName)
        << ",\"day\":" << day << ",\"hour\":" << hour << ",\"minute\":" << minute
        << ",\"dialog\":" << inDialogue()
        << ",\"dialogNpc\":" << (inDialogue() && d.Npc ? text(d.Npc->GetInstanceName()) : "null")
        << ",\"dialogInfo\":" << (inDialogue() && d.Info ? text(d.Info->name) : "null")
        << ",\"trade\":" << tradeMode()
        << ",\"selecting\":" << selecting()
        << ",\"choices\":[";
    if (selecting()) {
        auto& lines = d.DlgChoice->ListTextLines;
        for (int i = 0; i < lines.GetNum(); ++i)
            out << (i ? "," : "") << text(lines[i]->Text);
    }
    out << ']'
        << ",\"inventoryOpen\":" << bool(player->inventory2.IsOpen())
        << ",\"game_testmode\":" << ogame->game_testmode
        << ",\"consoleOpen\":" << (zCConsole::cur_console && zCConsole::cur_console->IsVisible())
        << ",\"dxFrame\":" << hasDxFrame();
    alpha.append(out);
    out << ",\"cameraDirection\":";
    direction(out, zCCamera::activeCam ? zCCamera::activeCam->connectedVob : nullptr);
    out << ",\"physics\":" << bool(player->physicsEnabled)
        << ",\"staticCollision\":" << bool(player->collDetectionStatic)
        << ",\"dynamicCollision\":" << bool(player->collDetectionDynamic)
        << ",\"focus\":" << (focus ? text(focus->GetInstanceName()) : "null")
        << ",\"hero\":";
    stats(out, player);
    out << ",\"hud\":[";
    int count = 0;
    hud(out, screen, count);
    out << "]}";
}

} // namespace

zCMenuItem* selectedOption(zCMenu& menu) {
    auto* item = menu.GetActiveItem();
    if (!item || item->GetIsDisabled()) return nullptr;
    // Stock game scripts select the label and bind its arrows to the next control.
    if (item->m_parItemFlags & IT_EFFECTS_NEXT) {
        const int index = menu.m_mainSel;
        if (index < 0 || index >= menu.m_listItems.GetNumInList() - 1) return nullptr;
        item = menu.m_listItems[index + 1];
    }
    if (!item || item->GetIsDisabled() || !item->GetIsVisible()) return nullptr;
    return item->GetType() == MENU_ITEM_CHOICEBOX || item->GetType() == MENU_ITEM_SLIDER ? item : nullptr;
}

Reply inspectMenu(oCMenu_Log* journal, JournalFocus focus) {
    auto* active = zCMenu::GetActive();
    if (!active) throw std::runtime_error("No active menu");
    std::string scene;
    auto* world = ogame ? ogame->GetGameWorld() : nullptr;
    auto* actor = player;
    // A title world can have a single NPC without an active player. Do not
    // guess which one the camera follows if the scene has several actors.
    if (world && !actor && !zCMenu::inGameMenu && world->voblist_npcs) {
        const auto* first = world->voblist_npcs->next;
        if (first && !first->next) actor = first->data;
    }
    if (world && actor && actor->GetHomeWorld() == world) {
        const auto p = actor->GetPositionWorld();
        auto* armor = actor->GetEquippedArmor();
        std::ostringstream data;
        data.precision(9);
        data << ",\"scene\":{\"world\":" << text(world->worldName)
             << ",\"actor\":" << text(actor->GetInstanceName())
             << ",\"armor\":" << (armor ? text(armor->GetInstanceName()) : "null")
             << ",\"x\":" << p.n[0] << ",\"y\":" << p.n[1] << ",\"z\":" << p.n[2] << "}";
        scene = data.str();
    }
    auto* item = active->GetActiveItem();
    std::string option;
    if (journal) {
        const auto tab = selectedTab(*journal);
        const auto pane = focus == JournalFocus::Tabs ? "tabs" : focus == JournalFocus::List ? "list" : "content";
        const int count = tab.list->m_list.GetNumInList();
        const int index = tab.list->m_cur_element;
        std::ostringstream data;
        data << ",\"journal\":{\"tab\":\"" << tab.name << "\",\"focus\":\"" << pane
             << "\",\"count\":" << count;
        if (count == 0) data << ",\"index\":null,\"title\":null,\"content\":null";
        else {
            if (index < 0 || index >= count) throw std::runtime_error("Invalid journal selection");
            auto& row = tab.list->m_list[index];
            data << ",\"index\":" << index << ",\"title\":" << text(row.title)
                 << ",\"content\":" << text(row.content);
        }
        option = data.str() + "}";
    } else if (auto* control = selectedOption(*active)) {
        if (control->GetType() == MENU_ITEM_CHOICEBOX)
            option = ",\"value\":" + text(static_cast<zCMenuItemChoice*>(control)->GetStringByOption());
        else
            option = ",\"value\":" + std::to_string(static_cast<zCMenuItemSlider*>(control)->GetValue());
    }
    return {"{\"name\":" + text(active->GetName()) +
        ",\"inGame\":" + (zCMenu::inGameMenu ? "true" : "false") +
        ",\"item\":" + (item ? text(item->GetName()) : "null") +
        ",\"label\":" + (item ? text(item->GetText(0)) : "null") + option + scene + "}"};
}

AlphaStats readAlphaStats() {
    AlphaStats result;
    if (!zrenderer) return result;
    zTRnd_Stats stats;
    // The SDK constructor is empty. Detect a renderer leaving the field untouched.
    stats.numAlphaPolys = -1;
    zrenderer->GetStatistics(stats);
    if (stats.numAlphaPolys >= 0) result.numAlphaPolys = stats.numAlphaPolys;
#ifndef GOTHICTEST_G1
    result.alphaLimitReached = zrenderer->GetAlphaLimitReached() != 0;
#endif
    return result;
}

Reply inspect(const Command& command, int frame, const AlphaStats& alpha) {
    std::ostringstream out;
    out << std::boolalpha;
    out.precision(9);
    if (command.action == Action::Vob) {
        inspectVob(out, command.name);
    } else if (command.action == Action::Journal) {
        journal(out, command.name);
    } else if (command.action == Action::State) {
        state(out, frame, alpha);
    } else {
        const int id = parser->GetIndex(zSTRING(command.name.c_str()));
        auto symbol = id >= 0 ? parser->GetSymbol(id) : nullptr;
        if (!symbol) throw std::invalid_argument("Unknown Daedalus symbol: " + command.name);
        if (command.action == Action::Global || command.action == Action::SetGlobal) {
            if (symbol->type != zPAR_TYPE_INT || symbol->ele != 1 || symbol->HasFlag(zPAR_FLAG_CLASSVAR))
                throw std::invalid_argument("Expected a scalar global integer");
            if (command.action == Action::SetGlobal) {
                if (symbol->parent || symbol->HasFlag(zPAR_FLAG_CONST) || symbol->HasFlag(zPAR_FLAG_EXTERNAL))
                    throw std::invalid_argument("Expected a writable global integer: " + command.name);
                symbol->SetValue(command.number, 0);
            }
            int value;
            symbol->GetValue(value, 0);
            out << value;
        } else {
            if (symbol->type != zPAR_TYPE_INSTANCE) throw std::invalid_argument("Expected an instance");
            const auto type = command.action == Action::Item ? "C_ITEM" : "C_NPC";
            if (parser->GetBaseClass(id) != parser->GetIndex(zSTRING(type)))
                throw std::invalid_argument(std::string("Expected instance of ") + type);
            if (command.action == Action::Item) {
                out << player->inventory2.GetAmount(id);
            } else {
                out << '[';
                int count = 0;
                for (auto node = ogame->GetGameWorld()->voblist_npcs->next; node; node = node->next) {
                    if (!node->data || node->data->GetInstance() != id) continue;
                    if (count++) out << ',';
                    stats(out, node->data);
                }
                out << ']';
            }
        }
    }
    return {out.str()};
}

} // namespace gothicTest::GT_VARIANT

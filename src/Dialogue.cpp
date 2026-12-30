#include "Dialogue.hpp"
#include <cstring>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {

auto& dialogue() { return oCInformationManager::GetInformationManager(); }
bool skipping = false;

int symbol(const std::string& name) {
    const int id = parser->GetIndex(zSTRING(name.c_str()));
    if (id < 0) throw std::invalid_argument("Unknown dialogue symbol: " + name);
    return id;
}

oCInfo* info(int id) {
    auto entry = ogame->GetInfoManager()->GetInformation(id);
    if (!entry || entry->GetInstance() != id) throw std::invalid_argument("Unknown C_INFO");
    return entry;
}

} // namespace

bool knows(const std::string& name) {
    return info(symbol(name))->WasTold() != 0;
}

bool inDialogue() { return !dialogue().HasFinished(); }

void checkDialoguePartner() {
    // The information manager outlives a game world. Compare addresses only,
    // before dereferencing any NPC left over from a previous world.
    auto* const partner = dialogue().Npc;
    if (!partner || !inDialogue()) return;
    auto* const list = ogame->GetGameWorld()->voblist_npcs;
    for (auto node = list ? list->next : nullptr; node; node = node->next)
        if (node->data == partner) return;
    throw std::runtime_error("Dialogue partner does not belong to the current world");
}

bool selecting() {
    auto& d = dialogue();
    return inDialogue() && d.IsWaitingForSelection && d.DlgChoice &&
        d.DlgChoice->IsActive() && d.DlgChoice->Choices > 0;
}

void talk(const std::string& name) {
    auto& d = dialogue();
    const int id = symbol(name);
    if (inDialogue()) {
        if (d.Npc && d.Npc->GetInstance() == id) return;
        throw std::runtime_error("Already talking to another NPC");
    }
    oCNpc* npc = nullptr;
    for (auto node = ogame->GetGameWorld()->voblist_npcs->next; node; node = node->next) {
        auto candidate = node->data;
        if (!candidate || candidate == player || candidate->GetInstance() != id ||
            candidate->GetHomeWorld() != ogame->GetWorld()) continue;
        if (npc) throw std::runtime_error("Ambiguous NPC: " + name);
        npc = candidate;
    }
    if (!npc || npc->IsDead() || npc->GetDistanceToVob(*player) > 1200)
        throw std::runtime_error("No living NPC nearby: " + name);
    player->SetHeadingYWorld(npc);
    if (npc->GetBodyState() == BS_STAND) npc->SetHeadingYWorld(player);
    npc->AssessTalk_S(player);
}

bool skippingSpeech() { return skipping; }

// A busy actor (smith, cook, seated NPC) gets the turn command only after
// leaving the interaction. Let the engine finish that transition first.
void alignDialogueTurn() {
    auto& d = dialogue();
    if (!inDialogue() || !d.Npc || d.IsWaitingForSelection) return;
    auto align = [](oCNpc* actor, oCNpc* partner) {
        if (actor->GetBodyState() != BS_STAND || actor->GetInteractMob()) return;
        auto msg = actor->GetEM()->GetActiveMessage();
        if (!msg || msg->_GetClassDef() != oCMsgMovement::classDef ||
            msg->GetSubType() != oCMsgMovement::EV_TURNTOVOB) return;
        if (static_cast<oCMsgMovement*>(msg)->targetVob == partner)
            actor->SetHeadingYWorld(partner);
    };
    align(d.Npc, player);
    align(player, d.Npc);
}

// Keep movement and combat on the normal clock. Larger animation steps can
// overshoot turns, so cap the engine multiplier even at maximum playback.
SkipScope::SkipScope(int speed) : previous(ztimer->factorMotion) {
    skipping = true;
    ztimer->SetMotionFactor(speed > 1 ? 2.f : 1.f);
}

SkipScope::~SkipScope() {
    ztimer->SetMotionFactor(previous);
    skipping = false;
}

void skipSpeech() {
    auto& d = dialogue();
    if (inDialogue() && !d.IsWaitingForSelection && d.Npc) {
        if (auto cs = ogame->GetWorld()->csPlayer) {
            cs->StopAllOutputUnits(d.Npc);
            cs->StopAllOutputUnits(player);
        }
    }
}

static int optionIndex(const std::string& option) {
    if (!selecting()) throw std::runtime_error("No active dialogue choice");
    auto& d = dialogue();
    const int id = symbol(option);
    zSTRING label;
    if (d.Mode == oCInformationManager::INFO_MGR_MODE_CHOICE && d.Info) {
        for (auto node = d.Info->listChoices.next; node; node = node->next) {
            if (node->data && node->data->Function == id) label = node->data->Text;
        }
    } else {
        const auto entry = info(id);
        if (!d.Npc || entry->GetNpcID() != d.Npc->GetInstance())
            throw std::runtime_error("Option belongs to another NPC: " + option);
        label = entry->GetText();
    }

    // Both inspection and selection use the actual active choice window.
    auto* view = d.DlgChoice;
    int index = -1;
    for (int i = 0; i < view->ListTextLines.GetNum(); ++i) {
        auto line = view->ListTextLines[i];
        if (!line || !label.Length() || std::strcmp(line->Text.ToChar(), label.ToChar())) continue;
        if (index >= 0) throw std::runtime_error("Ambiguous dialogue label: " + option);
        index = i;
    }
    return index < view->Choices ? index : -1;
}

bool offers(const std::string& option) {
    return optionIndex(option) >= 0;
}

void choose(const std::string& option) {
    const int index = optionIndex(option);
    if (index < 0) throw std::runtime_error("Option not offered: " + option);
    auto* view = dialogue().DlgChoice;
    view->Select(index);
    view->HandleEvent(KEY_RETURN);
}

} // namespace gothicTest::GT_VARIANT

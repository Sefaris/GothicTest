#include "LiveEvents.hpp"
#include "Dialogue.hpp"
#include "Inspect.hpp"
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>

HOOKSPACE(LiveEventHooks, GetGameVersion() == GT_VERSION);
namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
thread_local LiveEvents* current = nullptr;
// SDK zCCsPlayer.h, oSpell.h. Observe accepted engine events even with subtitles off.
#ifdef GOTHICTEST_G1
constexpr unsigned long startAddress = 0x0041D2E0, castAddress = 0x0047CFB0;
#else
constexpr unsigned long startAddress = 0x0041D850, castAddress = 0x00485360;
#endif
zCCSCutsceneContext* __fastcall start(zCCSPlayer*, void*, int, zCVob*);
auto originalStart = Union::CreateHook(reinterpret_cast<void*>(startAddress), &start, Union::HookType::Hook_Detours);
zCCSCutsceneContext* __fastcall start(zCCSPlayer* cs, void* edx, int index, zCVob* actor) {
    auto* unit = originalStart(cs, edx, index, actor);
    if (unit && current && actor && player) {
        try { current->line(cs, index, actor); }
        catch (...) { current->lost(); } // Never unwind through ZenGin.
    }
    return unit;
}

int __fastcall castSpell(oCSpell*, void*);
auto originalCast = Union::CreateHook(reinterpret_cast<void*>(castAddress), &castSpell, Union::HookType::Hook_Detours);
int __fastcall castSpell(oCSpell* spell, void* edx) {
    const bool own = current && player && spell && spell->spellCasterNpc == player;
    const int id = own ? spell->spellID : -1;
    const int result = originalCast(spell, edx);
    if (own && result) current->cast(id);
    return result;
}
}

LiveEvents::Scope::Scope(LiveEvents* active, int tick) : previous(current) {
    current = active;
    if (active) active->tick_ = tick;
}
LiveEvents::Scope::~Scope() { current = previous; }

void LiveEvents::reset() {
    partner_.clear();
    tape_.clear();
    lastSpell = castTick = -1;
}

void LiveEvents::append(const std::string& type, const std::string& extra) {
    tape_.append(tick_, conversation_, "\"type\":" + quote(type) + ",\"participant\":" + partner_ + extra);
}

void LiveEvents::sync(int tick) {
    tick_ = tick;
    auto* npc = inDialogue() ? oCInformationManager::GetInformationManager().Npc : nullptr;
    const auto next = npc ? text(npc->GetInstanceName()) : std::string{};
    if (next == partner_) return;
    if (!partner_.empty()) append("end");
    partner_ = next;
    if (npc) {
        ++conversation_;
        append("start", ",\"name\":" + text(npc->GetName(0), true));
    }
}

unsigned LiveEvents::choice(int tick, const std::string& json, const std::string& receipt) {
    // Enter may have synchronously closed the conversation.
    tick_ = tick;
    const auto tag = receipt.empty() ? std::string{} : ",\"receiptId\":" + quote(receipt);
    if (!partner_.empty()) append("choice", ",\"choice\":" + json + tag);
    const auto seq = partner_.empty() ? 0 : cursor();
    sync(tick);
    return seq;
}

void LiveEvents::line(zCCSPlayer* cs, int index, zCVob* actor) {
    if (!inDialogue()) return;
    auto* npc = oCInformationManager::GetInformationManager().Npc;
    if (!npc || (actor != player && actor != npc)) return;
    sync(tick_);
    auto* block = cs->ownerManager && index >= 0 ? cs->ownerManager->LibGet(index) : nullptr;
    const auto speaker = text((actor == player ? player : npc)->GetInstanceName());
    const auto prefix = ",\"speaker\":" + speaker + ",\"unit\":" + std::to_string(index);
    bool wrote = false;
    for (int i = 0; block && i < block->GetNumOfChilds(); ++i) {
        auto* child = block->GetChild(i);
        auto* message = child ? child->GetCommand() : nullptr;
        if (!message || message->_GetClassDef() != oCMsgConversation::classDef) continue;
        auto* line = static_cast<oCMsgConversation*>(message);
        append("line", prefix + ",\"id\":" + text(line->name) + ",\"text\":" +
            (line->text.Length() ? text(line->text, true) : "null"));
        wrote = true;
    }
    if (!wrote) append("line", prefix + ",\"id\":null,\"text\":null");
}
}
HOOKSPACE(Global, true);

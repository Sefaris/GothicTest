#include "LiveWorld.hpp"
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
LiveGeneration lifecycle;
bool installed = false;

// Only installed by a matching Live or observation session. Observe manual and scripted
// transitions too, including a reload which reuses the same zCWorld object.
template<unsigned long Address, class Result, class... Args>
struct Boundary {
    inline static Union::HookProviderDetours hook;
    static Result __fastcall enter(oCGame* game, void* edx, Args... args) {
        LiveGeneration::Transition transition(lifecycle);
        Union::Hook<decltype(&enter)> original(&hook);
        return original(game, edx, args...);
    }
    static bool install() {
        return hook.Enable(reinterpret_cast<void*>(Address), reinterpret_cast<void*>(&enter));
    }
};

// SDK oGame.h (Gothic_I_Classic and Gothic_II_Addon).
#ifdef GOTHICTEST_G1
constexpr unsigned long clearState = 0x0063B9E0, loadGame = 0x0063C070, loadSave = 0x0063C2A0,
    loadWorld = 0x0063A9D0, enterWorld = 0x0063EAD0, changeLevel = 0x0063CD60;
#else
constexpr unsigned long clearState = 0x006C5ED0, loadGame = 0x006C65A0, loadSave = 0x006C67D0,
    loadWorld = 0x006C4EA0, enterWorld = 0x006C96F0, changeLevel = 0x006C7290;
#endif
}

bool LiveWorld::enableGeneration() {
    if (!installed && GetGameVersion() == GT_VERSION) {
        installed = Boundary<clearState, void>::install() &&
            Boundary<loadGame, void, int, const zSTRING&>::install() &&
            Boundary<loadSave, void, int, int>::install() &&
            Boundary<loadWorld, int, const zSTRING&, zCWorld::zTWorldLoadMode>::install() &&
            Boundary<enterWorld, void, oCNpc*, int, const zSTRING&>::install() &&
            Boundary<changeLevel, void, const zSTRING&, const zSTRING&>::install();
    }
    return installed;
}

void LiveWorld::invalidate() { lifecycle.invalidate(); }
unsigned LiveWorld::generation() { return installed ? lifecycle.current() : 0; }
}

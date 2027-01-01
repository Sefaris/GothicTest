#pragma once
#include "Labels.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gothicTest {

enum class Action {
    Load, Save, NewGame, Advance, Key, State, Npc, Vob, Item, Global, Shot, Quit,
    Goto, Place, Walk, Distance, Give, Talk, Choose, Knows, Offers, Skip, Journal,
    TradeStock, TradeBuy, TradeSell, TradeOffer, TradeRequest, TradeAccept, TradeReset, TradeClose,
    Play, SetGlobal, WaitUntil, Equip, SimulateKill, SimulateHit, Take, Loot, UseItem, UseMob,
    StartVideo, StopVideo, Menu, KeyDown, KeyUp, MouseMove, MouseWheel, InventorySelect, InventorySelected,
    LoadingShot, Type, Text, WorldReady, Camera, ResetCamera, Hud, HitHero, Face, ReleaseKeys, Live, CommandCard,
    SkipLine, VirtualMouse, SaveSlots, Overlay, NpcFrame, TestFixture
};

using CameraPose = std::array<float, 7>;
enum class DamageType { Barrier, Blunt, Edge, Fire, Fly, Magic, Point, Fall };

struct Command {
    Action action;
    std::string name;
    int number = 0;
    int x = 0, z = 0;
    bool audio = false;
    std::vector<std::string> keys{};
    std::vector<int> loadingTargets{};
    bool recordLoading = false;
    CameraPose pose{};
    int element = -1; // Scalar global unless the command specifies an array index.
    DamageType damageType = DamageType::Edge;
    bool video = true;
    std::vector<std::array<int, 2>> deltas{};
    Label label{};
};

struct Reply {
    std::string json;
    std::vector<std::uint8_t> pixels;
};

Command parse(const std::string& line);
std::string quote(const std::string& text);

} // namespace gothicTest

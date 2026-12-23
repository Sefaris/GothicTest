#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace gothicTest {

enum class Action {
    Load, NewGame, Advance, Key, State, Npc, Item, Global, Shot, Quit,
    Goto, Place, Walk, Distance, Give, Talk, Choose, Knows, Offers, Skip, Journal,
    TradeStock, TradeBuy, TradeSell, TradeOffer, TradeRequest, TradeAccept, TradeReset, TradeClose,
    Play, SetGlobal, WaitUntil, Equip, SimulateKill, SimulateHit, Take, Loot, UseItem, UseMob,
    StartVideo, StopVideo
};

struct Command {
    Action action;
    std::string name;
    int number = 0;
    int x = 0, z = 0;
    bool audio = false;
};

struct Reply {
    std::string json;
    std::vector<std::uint8_t> pixels;
};

Command parse(const std::string& line);
std::string quote(const std::string& text);

} // namespace gothicTest

#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"
#include <unordered_map>

namespace GT_API { class oCNpc; }
namespace gothicTest::GT_VARIANT {

class LiveJournal {
    std::unordered_map<std::string, unsigned> topics_;
    unsigned serial_ = 0;
public:
    void reset() { topics_.clear(); }
    Reply read(const std::string& query, bool full = false);
};

Reply readFlags(const std::string& names);
Reply readInfos(GT_API::oCNpc* npc);
std::string scriptName(int index);

}

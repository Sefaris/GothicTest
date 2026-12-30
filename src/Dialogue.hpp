#pragma once
#include "Engine.hpp"
#include <string>

namespace gothicTest::GT_VARIANT {
void talk(const std::string& npc);
bool offers(const std::string& option);
void choose(const std::string& option);
bool selecting();
bool inDialogue();
void checkDialoguePartner();
void skipSpeech();
void alignDialogueTurn();
bool skippingSpeech();
struct SkipScope {
    explicit SkipScope(int speed);
    ~SkipScope();
    float previous;
};
bool knows(const std::string& info);
}

#include "CommandBuffer.hpp"
#include "AttackWindow.hpp"
#include "DialogueTape.hpp"
#include "LiveGeneration.hpp"
#include "PathSearch.hpp"
#include "GameEncoding.hpp"
#include "Playback.hpp"
#include "Protocol.hpp"
#include "VideoRecorder.hpp"
#include "AudioBuffer.hpp"
#include "AlphaStats.hpp"
#include "HeldInput.hpp"
#include "Plunder.hpp"
#include "LoadingCapture.hpp"

#include <sstream>
#include <stdexcept>
#include <string>

using namespace gothicTest;

int main() {
    const auto fixture = parse("testfixture practice-loot");
    if (fixture.action != Action::TestFixture || fixture.name != "practice-loot") return 210;
    for (auto line : {"testfixture", "testfixture SOTF_DEBUG", "testfixture x extra", "testfixture x;quit", "testfixture x/y", "testfixture x_1"}) {
        try { parse(line); return 211; } catch (const std::invalid_argument&) {}
    }
    const auto batch = parse("npcframe A B_1 C");
    if (batch.action != Action::NpcFrame || batch.keys != std::vector<std::string>{"A", "B_1", "C"}) return 208;
    for (auto line : {"npcframe", "npcframe A A", "npcframe A b", "npcframe A B C?"}) {
        try { parse(line); return 209; } catch (const std::invalid_argument&) {}
    }
    const auto sample = parse("virtualmouse paused move -32768 32767");
    if (sample.action != Action::VirtualMouse || sample.number || sample.name != "paused" ||
        sample.deltas.size() != 1 || sample.deltas[0][0] != -32768 || sample.deltas[0][1] != 32767) return 205;
    if (parse("virtualmouse menu drag 1 -2 0 3").deltas.size() != 2 ||
        !parse("virtualmouse world click").number) return 206;
    for (auto line : {"virtualmouse world move 1", "virtualmouse world move 32768 0",
                      "virtualmouse world move 0 0 0 0", "virtualmouse paused click 0 0",
                      "virtualmouse menu drag", "virtualmouse menu drag 1 1 2 2 3 3 4 4 5 5 6 6 7 7",
                      "virtualmouse menu move 4junk 0", "virtualmouse live click", "virtualmouse paused down"}) {
        try { parse(line); return 207; } catch (const std::invalid_argument&) {}
    }
    if (parse("skipline").action != Action::SkipLine) return 203;
    try { parse("skipline extra"); return 204; } catch (const std::invalid_argument&) {}
    {
        LiveGeneration state;
        const auto initial = state.current();
        {
            LiveGeneration::Transition load(state);
            LiveGeneration::Transition nestedEntry(state);
            try { state.current(); return 181; } catch (const std::runtime_error&) {}
        }
        if (state.current() != initial + 1) return 182;
        const auto sameWorld = state.current();
        { LiveGeneration::Transition away(state); }
        { LiveGeneration::Transition back(state); }
        if (state.current() <= sameWorld) return 183;
        DialogueGuard guard;
        const std::string receipt = "12121212-1212-4212-8212-121212121212";
        for (const auto& changed : {"A:2:menu1", "A:1:menu2", "B:1:menu1"}) {
            guard.arm("A:1:menu1");
            try { guard.consume(changed, receipt); return 184; } catch (const std::runtime_error&) {}
        }
        guard.arm("A:1:menu1");
        guard.consume("A:1:menu1", receipt);
        try { guard.consume("A:1:menu1", receipt); return 185; } catch (const std::runtime_error&) {}
        guard.arm("A:1:menu1");
        try { guard.consume("A:1:menu1", std::string(36, '"')); return 186; }
        catch (const std::invalid_argument&) {}
        DialogueTape tape;
        tape.append(1, 1, "\"receiptId\":\"" + receipt + "\"");
        if (tape.cursor() != 1 || tape.read(0, 1).find(receipt) == std::string::npos) return 187;
        tape.lost();
        if (tape.read(0, 1).find("\"gap\":true") == std::string::npos) return 188;
    }
    {
        struct Pane { bool open; bool IsOpen() const { return open; } };
        struct Link { Pane* data; Link* next; };
        Pane hero{true}, corpse{true}, extra{false};
        Link third{&extra, nullptr}, second{&corpse, &third}, first{&hero, &second};
        if (plunderPane(&first, &hero, true) != &corpse ||
            plunderPane(&first, &hero, false)) return 151;
        extra.open = true;
        if (plunderPane(&first, &hero, true)) return 152;
        extra.open = false;
        corpse.open = false;
        if (plunderPane(&first, &hero, true)) return 153;
        corpse.open = true;
        hero.open = false;
        if (plunderPane(&first, &hero, true)) return 154;
        hero.open = true;
        extra.open = true;
        if (!externalPane(&first, &hero).ambiguous) return 206;
        corpse.open = extra.open = false;
        const auto closed = externalPane(&first, &hero);
        if (closed.view || closed.ambiguous) return 207;
        LootPaneRevision revision;
        const auto firstPane = revision.observe(&corpse, false);
        if (!firstPane || !revision.tracking() || revision.observe(&corpse, false) != firstPane) return 214;
        const auto swapped = revision.observe(&extra, false);
        if (swapped == firstPane || revision.observe(nullptr, false) != swapped || !revision.tracking()) return 215;
        const auto reopened = revision.observe(&extra, false);
        if (reopened == swapped || revision.observe(nullptr, true) == reopened || !revision.tracking()) return 216;
        // Match LiveWorld::frame, including the gate between stamped reads.
        revision = {};
        if (revision.tracking() || revision.observe(nullptr, false)) return 217;
        const auto initial = revision.observe(&corpse, false);
        const auto frame = [&](Pane* pane) {
            if (revision.tracking()) revision.observe(pane, false);
        };
        frame(nullptr);
        frame(&extra);
        frame(nullptr);
        if (revision.observe(nullptr, false) == initial) return 218;
        struct Actor {
            struct Inventory { Actor* owner; Actor* GetOwner() { return owner; } } inventory2;
            int* world;
            bool dead;
            int* GetHomeWorld() { return world; }
            bool IsDead() { return dead; }
        };
        struct Entry { Actor* data; Entry* next; };
        int world = 1, other = 2;
        Actor a{{nullptr}, &world, true}, b{{nullptr}, &world, true}, self{{nullptr}, &world, true};
        Entry end{&b, nullptr}, start{&a, &end};
        Actor::Inventory generic{&a}, steal{&b};
        auto owner = [&](Actor::Inventory* view) {
            return corpseOwner(&start, view, &steal, &self, &world);
        };
        if (owner(&generic) || owner(&steal) != &b) return 208;
        struct Chest { Actor::Inventory* items; } chestA{&generic}, chestB{&b.inventory2};
        if (!chestView(&generic, &chestA, &steal) || chestView(&generic, &chestB, &steal) ||
            chestView(&generic, static_cast<Chest*>(nullptr), &steal)) return 213;
        a.inventory2.owner = &b;
        if (owner(&a.inventory2)) return 209;
        a.inventory2.owner = &a;
        if (owner(&a.inventory2) != &a) return 210;
        a.dead = false;
        b.world = &other;
        if (owner(&a.inventory2) || owner(&steal)) return 211;
        end.data = nullptr;
        b.world = &world;
        if (owner(&steal)) return 212;
        const auto key = parse("key ACTION_USE+RIGHT 1");
        if (key.keys.size() != 2 || key.keys[0] != "ACTION_USE" || key.keys[1] != "RIGHT") return 155;
        // An unbound physical digit must survive a separate arrow pulse.
        HeldInput gesture;
        constexpr int digit = 0x04, arrow = 0xC8;
        gesture.down(digit, 0);
        gesture.endFrame();
        gesture.down(arrow, 1);
        if (!gesture.pressed(digit) || gesture.keyEdge(digit) || !gesture.keyEdge(arrow)) return 156;
        gesture.endFrame();
        gesture.up(arrow);
        if (gesture.pressed(arrow) || !gesture.pressed(digit)) return 157;
        gesture.up(digit);
        if (gesture.pressed(digit)) return 158;
    }
    {
        DialogueTape tape;
        for (int i = 0; i < 514; ++i) tape.append(1,1,"\"type\":\"line\"");
        if (tape.read(0,1).find("\"seq\":3,") == std::string::npos ||
            tape.read(0,1).find("\"gap\":true") == std::string::npos ||
            tape.read(3,2).find("\"next\":5,") == std::string::npos) return 141;
        tape.clear();
        if (tape.read(5,2).find("\"gap\":true") == std::string::npos) return 142;
        tape.append(1,2,"\"type\":\"choice\"");
        if (tape.read(514,1).find("\"seq\":515,") == std::string::npos) return 143;
    }
    {
        // S_1HATTACK from a 140-frame clip. No animation restart between blows.
        struct Hit { int hitOptFrame, hitEndFrame; };
        const Hit hits[] = {{4,33}, {37,68}, {74,103}, {110,119}};
        StrikeCursor strike;
        unsigned serial = 0;
        for (int i = 0; i < 4; ++i) {
            const float impact = float(hits[i].hitOptFrame) + .62f;
            const auto before = attackWindow(hits, 4, i, true, 140, impact - 2);
            const auto during = attackWindow(hits, 4, i, false, 140, impact);
            if (before.index != i || before.marker != hits[i].hitOptFrame ||
                strike.update(serial, i * 4, 68, impact - 2, before) != std::string("wind-up")) return 111;
            const auto id = strike.id;
            if (id != unsigned(i + 1) ||
                strike.update(serial, i * 4 + 1, 68, impact, during, true) != std::string("active") ||
                strike.update(serial, i * 4 + 1, 68, impact, during) != std::string("active") ||
                strike.update(serial, i * 4 + 2, 68, impact + 1, during) != std::string("recovery") ||
                strike.id != id) return 112;
            if (attackWindow(hits, 4, 0, true, 140, impact).index != i) return 113;
        }
        const Hit moving[] = {{16,0}};
        const auto running = attackWindow(moving, 1, 0, true, 29, 17);
        if (running.index != 0 || running.marker != 16 || running.end != 29) return 117;
        const auto first = attackWindow(hits, 1, 0, true, 140, 38);
        if (first.index != 0 || first.end != 33 || attackWindow(hits, 5, 0, true, 140, 2).index != -1 ||
            attackWindow(hits, 4, 4, false, 140, 2).index != -1 ||
            attackWindow(hits, 1, 0, true, 24, 2).index != -1) return 114;
        strike.update(serial, 17, 68, 2, first);
        if (strike.id != 5 || strike.update(serial, 18, 68, 1, first) != std::string("wind-up") ||
            strike.id != 6 || strike.update(serial, 19, 68, 5, first) != std::string("active")) return 115;
        if (strike.update(serial, 20, 77, 12, estimatedWindow(20)) != std::string("active") ||
            strike.id != 7 || strike.index != -1) return 116;
    }
    {
        bool closed = false;
        const auto expand = [&](int id, auto emit) {
            if (id == 1) { emit(2, 1.f); emit(3, 5.f); emit(4, 18.f); }
            if (id == 2 && !closed) emit(4, 1.f);
            if (id == 3) { emit(4, 2.f); emit(1, 5.f); }
        };
        const auto cost = [](int id) { return id == 4 ? 0.f : 1.f; };
        if (findPath(5, 1, 4, expand, cost) != std::vector<int>{1,2,4}) return 101;
        closed = true;
        if (findPath(5, 1, 4, expand, cost) != std::vector<int>{1,3,4}) return 102;
        if (!findPath(5, 1, 5, expand, cost).empty()) return 103;
        if (findPath(5, 3, 3, expand, cost) != std::vector<int>{3}) return 104;
        if (parse("sense passage 0 0 160 1 0").keys.size() != 5) return 105;
    }
    if (parse("commandcard move forward 500").name != "move forward 500") return 106;
    const auto scan = parse("sense scan all 1500 120 20 0");
    if (scan.action != Action::Live || scan.name != "scan" ||
        scan.keys != std::vector<std::string>{"all", "1500", "120", "20", "0"} ||
        parse("sense choose choice:1:3").keys != std::vector<std::string>{"choice:1:3"} ||
        parse("sense cursor").action != Action::Live || parse("sense cursor").name != "cursor" ||
        parse("sense skip").action != Action::Live || parse("skip").action != Action::Skip) return 80;
    const auto fresh = parse("loadframes 0 0,50,100");
    const auto saved = parse("loadframes 13 10,75 video");
    const auto movie = parse("loadframes 1 - video");
    if (fresh.action != Action::NewGame || fresh.recordLoading ||
        fresh.loadingTargets != std::vector<int>{0, 50, 100} ||
        saved.action != Action::Load || saved.number != 13 || !saved.recordLoading ||
        saved.loadingTargets != std::vector<int>{10, 75} ||
        !movie.recordLoading || !movie.loadingTargets.empty() ||
        parse("loadshot 7").action != Action::LoadingShot || parse("loadshot 1").number != 1)
        return 41;
    for (const auto invalid : {"loadframes 0", "loadframes 0 -", "loadframes 0 0,", "loadframes 1 101",
        "loadframes 1 -1", "loadframes 21 50", "loadframes 0 20,10", "loadframes 0 20,20",
        "loadframes 0 1,2,3,4,5,6,7,8,9", "loadframes 1 50 shot", "loadframes 0 0 video extra",
        "loadshot", "loadshot 8", "loadshot -1", "loadshot 0 extra"}) {
        try { parse(invalid); return 42; } catch (const std::invalid_argument&) {}
    }
    if (!preferLoadingFrame(0, -1, 2) || preferLoadingFrame(0, 2, 2) ||
        !preferLoadingFrame(100, 97, 97) || !preferLoadingFrame(50, 45, 52) ||
        preferLoadingFrame(50, 48, 52) || preferLoadingFrame(50, 49, 56)) return 43;
    for (const std::string key : {"B", "C", "M", "A", "R", "V", "I", "N", "4", "2", "F2", "ESCAPE"}) {
        const auto press = parse("key " + key + " 1");
        if (press.action != Action::Key || press.keys != std::vector<std::string>{key} || press.number != 1)
            throw std::runtime_error("Invalid character screen key");
    }
    for (const std::string action : {"TURN_LEFT", "TURN_RIGHT", "WEAPON", "ATTACK", "ATTACK_LEFT",
            "ATTACK_RIGHT", "BLOCK", "SNEAK", "INVENTORY", "JUMP"}) {
        const auto key = "ACTION_" + action;
        if (parse("keydown " + key).name != key || parse("keyup " + key).name != key ||
            parse("key " + key + " 1").keys != std::vector<std::string>{key})
            throw std::runtime_error("Invalid gameplay binding");
    }
    const auto motion = parse("mousemove -32 17");
    const auto up = parse("mousewheel UP"), down = parse("mousewheel DOWN");
    if (up.action != Action::MouseWheel || up.number != 1 || up.x || up.z ||
        down.action != Action::MouseWheel || down.number != -1 || down.x || down.z ||
        motion.number != 0) return 40;
    if (motion.action != Action::MouseMove || motion.x != -32 || motion.z != 17 ||
        parse("keydown CTRL").action != Action::KeyDown || parse("keyup MOUSE_LEFT").action != Action::KeyUp ||
        parse("key X 1").keys != std::vector<std::string>{"X"} ||
        parse("inventory").action != Action::InventorySelected ||
        parse("inventory ITMW_AXE").action != Action::InventorySelect) return 31;
    for (const auto invalid : {"keydown", "keyup CTRL UP", "keydown CTRL+UP", "mouseMove 2 3",
        "mousemove -32769 0", "mousemove 0 32768", "mousemove 1.5 0", "mousemove 1", "mousemove 1 2 3",
        "mousewheel", "mousewheel down", "mousewheel WHEELUP", "mousewheel LEFT", "mousewheel UP 2",
        "inventory ONE TWO", "inventory ../ITEM"}) {
        try { parse(invalid); return 32; } catch (const std::invalid_argument&) {}
    }
    HeldInput held;
    if (!held.down(1, 10) || !held.actionEdge(10) || !held.keyEdge(1)) return 33;
    held.endFrame();
    if (!held.down(2, 20) || !held.actionEdge(20) || held.actionEdge(10) || held.keyEdge(1)) return 34;
    if (held.down(3, 10) || !held.keyEdge(3) || held.actionEdge(10)) return 35;
    try { held.down(1, 10); return 36; } catch (const std::invalid_argument&) {}
    if (held.up(1) || !held.active(10) || held.up(2) != 20 || held.up(3) != 10 || held.active(10)) return 37;
    if (held.down(4, 0) || held.active(0) || !held.pressed(4) || held.up(4)) return 38;
    const auto alphaFields = [](const AlphaStats& stats) {
        std::ostringstream out;
        stats.append(out);
        return out.str();
    };
    if (alphaFields({}) != R"(,"numAlphaPolys":null,"alphaLimitReached":null)" ||
        alphaFields({42, std::nullopt}) != R"(,"numAlphaPolys":42,"alphaLimitReached":null)" ||
        alphaFields({0, false}) != R"(,"numAlphaPolys":0,"alphaLimitReached":false)" ||
        alphaFields({271, true}) != R"(,"numAlphaPolys":271,"alphaLimitReached":true)") return 30;
    const auto chord = parse("key CTRL+UP 12");
    const auto element = parse("setglobalat FLAGS 4094 -2147483648");
    if (element.action != Action::SetGlobal || element.element != 4094 || element.number != INT32_MIN ||
        element.name != "FLAGS" || parse("globalat FLAGS 0").element != 0 ||
        parse("globalat FLAGS 3").action != Action::Global || parse("global FLAGS").element != -1 ||
        parse("setglobal FLAGS 3").element != -1) return 63;
    const auto impact = parse("hithero WOLF 10 EDGE");
    if (impact.action != Action::HitHero || impact.name != "WOLF" || impact.number != 10 ||
        impact.damageType != DamageType::Edge || !parse("hithero - 10 FALL").name.empty() ||
        parse("hithero - 1 POINT").damageType != DamageType::Point) return 64;
    if (parse("text c499").action != Action::Text || parse("text c499").name != u8"ę") return 65;
    const auto camera = parse("camera -12.5 2 3 4 5 6 65");
    const auto titlePose = parse("menu camera 1 2 3 4 5 6 65");
    if (titlePose.action != Action::Menu || titlePose.name != "camera" || titlePose.pose[6] != 65 ||
        titlePose.number != 1 || parse("menu camera reset").name != "resetCamera") return 66;
    if (camera.action != Action::Camera || camera.pose[0] != -12.5f || camera.pose[6] != 65 ||
        parse("camera reset").action != Action::ResetCamera || parse("hud hide").action != Action::Hud ||
        parse("worldready").action != Action::WorldReady) return 62;
    if (parse("type 736f7466206465627567").name != "sotf debug" ||
        parse("type 41").action != Action::Type ||
        parse("key SC_207+SC_33 1").keys != std::vector<std::string>{"SC_207","SC_33"}) return 61;
    if (chord.action != Action::Key || chord.number != 12 ||
        chord.keys != std::vector<std::string>{"CTRL", "UP"} ||
        parse("key SHIFT+W+LEFT 300").keys.size() != 3 ||
        parse("key TAB 1").keys != std::vector<std::string>{"TAB"}) return 22;
    static_assert(AudioBuffer::perRender(40) * 40 == AudioBuffer::rate);
    static_assert(AudioBuffer::perRender(60) * 60 == AudioBuffer::rate);
    AudioBuffer audio;
    const AudioBuffer::StereoFrame packet[] = {101, 202, 303};
    audio.append(packet, 3);
    if (audio.ready(4)) return 12;
    audio.append(nullptr, 2);
    if (!audio.ready(4) || audio.data()[2] != 303 || audio.data()[3] != 0) return 13;
    audio.consume(4);
    audio.append(packet, 3);
    if (audio.data()[0] != 0 || audio.data()[1] != 101 || audio.data()[3] != 303) return 14;
    audio.clear();
    if (audio.ready(1)) return 15;
    VideoClock smooth{60}, normal{40};
    if (smooth.renders(1) != 1 || smooth.renders(1) != 2 || smooth.renders(38) != 57 ||
        normal.renders(1) != 1 || normal.renders(300) != 300) return 10;
    const auto video = parse("startvideo 1-002-City 60");
    const auto voice = parse("startvideo 1-002-Voice 40 audio-only");
    if (!video.video || voice.video || !voice.audio || voice.number != 40) return 70;
    if (video.action != Action::StartVideo || video.name != "1-002-City" || video.number != 60 || video.audio ||
        !parse("startvideo 1-002-City 60 audio").audio || !parse("startvideo 1-002-City 40 audio").audio ||
        parse("startvideo 2-1-test 40").number != 40 ||
        parse("stopvideo").action != Action::StopVideo) return 11;
    static_assert(codePage("pl") == 1250 && codePage("ru") == 1251);
    static_assert(codePage("de") == 1252 && codePage("en") == 1252);
    static_assert(codePage("") == 0 && codePage("unknown") == 0);
    CommandBuffer buffer;
    std::string command;
    if (!buffer.append("lo") || buffer.take(command) || !buffer.append("ad 1\nstate\nad") ||
        !buffer.take(command) || command != "load 1" ||
        !buffer.take(command) || command != "state" || buffer.take(command) ||
        !buffer.append("vance 2\n") || !buffer.take(command) || command != "advance 2") return 3;
    const auto demo = parse("overlay set name 100 0 2000 ff0033 Zażółć | quit");
    if (demo.label.text != "Zażółć | quit" || demo.label.rgb != 0xff0033 ||
        demo.label.x != 100 || demo.label.ttl != 2000) return 101;
    Labels labels;
    const auto now = Labels::Clock::now();
    labels.update(demo.label, now);
    const auto pinned = parse("overlay set pinned 0 0 0 000000 alias").label;
    labels.update(pinned, now);
    labels.update(pinned, now);
    if (labels.visible(now).size() != 2 || labels.visible(now+std::chrono::seconds(2)).size()!=1) return 102;
    labels.update(parse("overlay remove pinned").label, now);
    if (!labels.visible(now).empty()) return 103;
    labels.update(pinned, now);
    labels.update(parse("overlay clear").label, now);
    if (!labels.visible(now).empty()) return 104;
    const std::string full(maxCommandBytes, 'x');
    if (!buffer.append(full) || !buffer.append("\n") || !buffer.take(command) || command != full ||
        !buffer.append(full) || buffer.append("x\n")) return 4;
    static_assert(timeMultiplier('3') == 3 && timeMultiplier('5') == 5 && timeMultiplier('8') == 8);
    static_assert(timeMultiplier('0') == 5 && timeMultiplier('X') == 5);
    static_assert(frameInterval(1).count() == 25000 && frameInterval(5).count() == 5000);
    static_assert(liveFrameSeconds(0.f) == 0.001f && liveFrameSeconds(0.05f) == 0.05f);
    static_assert(liveFrameSeconds(3.f) == 0.1f);
    static_assert(mouseGain(0) == 1 && mouseGain(17) == 1 && mouseGain(100) == 1);
    static_assert(mouseGain(3) > 5 && mouseGain(0.5f) == mouseGain(1));
    static_assert(mouseGain(2) * 2 == mouseGain(4) * 4);
    static_assert(mouseGain(8) * 8 == mouseGain(4) * 4);
    if (parse("buy ITFO_APPLE 2").action != Action::TradeBuy || parse("sell ITEM 3").number != 3 ||
        parse("request ITEM 1").name != "ITEM" || parse("offer ORE 12").number != 12 ||
        parse("stock").action != Action::TradeStock || parse("accepttrade").action != Action::TradeAccept ||
        parse("resettrade").action != Action::TradeReset || parse("closetrade").action != Action::TradeClose) return 9;
    if (parse("menu pause").name != "pause" || parse("menu open").action != Action::Menu || parse("menu DOWN").name != "DOWN" ||
        parse("menu advance 300").number != 300 || parse("menu ESC").action != Action::Menu ||
        parse("menu escape").name != "escape" || parse("menu escape").action != Action::Menu ||
        parse("menu ENTER").name != "ENTER" || parse("menu UP").name != "UP" ||
        parse("menu journal").action != Action::Menu || parse("menu journal").name != "journal" ||
        parse("menu LEFT").name != "LEFT" || parse("menu RIGHT").name != "RIGHT" ||
        parse("menu WHEELUP").name != "WHEELUP" || parse("menu WHEELDOWN").name != "WHEELDOWN" ||
        parse("menu WHEELUP").action != Action::Menu || parse("menu WHEELDOWN").number != 2) return 20;
    if (parse("menu SC_36").name != "SC_36" || parse("menu SC_237").number != 2) return 71;
    if (parse("menu MOUSE_RIGHT").name != "MOUSE_RIGHT" || parse("menu MOUSE_LEFT").action != Action::Menu ||
        parse("menu MOUSE_MIDDLE").number != 2) return 72;
    const auto menuMotion = parse("menu mousemove -10 15");
    if (menuMotion.action != Action::Menu || menuMotion.x != -10 || menuMotion.z != 15 || menuMotion.number != 1) return 73;
    if (parse("save 1").action != Action::Save || parse("save 1").number != 1 ||
        parse("save 20").number != 20 || !parse("save 20").name.empty() ||
        parse("save 20 overwrite").name != "overwrite" ||
        parse("saveslots").action != Action::SaveSlots) return 21;
    if (parse("newgame").action != Action::NewGame || parse("load 20").number != 20 || parse("advance 1").action != Action::Advance ||
        parse("vob FLAG_01").action != Action::Vob || parse("vob FLAG_01").name != "FLAG_01" ||
        parse("npc PC_HERO").name != "PC_HERO" || parse("key SPACE 2").number != 2 ||
        parse("face -12 8").action != Action::Face || parse("face -12 8").x != -12 ||
        parse("face -12 8").z != 8 || parse("releasekeys").action != Action::ReleaseKeys ||
        parse("keydown ACTION_FORWARD").name != "ACTION_FORWARD" ||
        parse("give ITMI_GOLD 100").number != 100 || parse("walk CITY 120").action != Action::Walk ||
        parse("talk NPC_1").action != Action::Talk || parse("choose DIA_A").action != Action::Choose ||
        parse("offers DIA_A").action != Action::Offers ||
        parse("waituntil 23 59").number != 1439 || parse("waituntil 0 0").number != 0 ||
        parse("goto WP").number != 60 || parse("goto WP 3").number != 3 ||
        parse("equip SWORD").action != Action::Equip || parse("simulatekill WOLF").action != Action::SimulateKill ||
        parse("simulatehit RIVAL").action != Action::SimulateHit || parse("take HERB").action != Action::Take ||
        parse("loot HEART").action != Action::Loot || parse("useitem NOTE").action != Action::UseItem ||
        parse("usemob LAB").action != Action::UseMob ||
        parse("play").action != Action::Play || parse("setglobal FOO -2147483648").number != INT32_MIN ||
        parse("journal").action != Action::Journal || parse("journal TOPIC_CITY").name != "TOPIC_CITY" ||
        parse("knows DIA_B").action != Action::Knows || parse("goto WP").action != Action::Goto ||
        parse("distance WP").action != Action::Distance || parse("skip").action != Action::Skip ||
        parse("place -4 5 6").x != -4 || parse("move 10 -20 40").z != -20 ||
        quote("a\"\r\\") != "\"a\\\"\\u000d\\\\\"") return 1;
    for (auto input : {"", "stock 1", "offer ORE 0", "request ITEM -1", "buy X 10001", "sell A.B 1", "accepttrade X", "menu", "menu open 1", "menu pause 1", "menu SPACE", "menu advance 0", "menu advance 301", "newgame 1", "load", "load 0", "load 21", "load -1", "load 1x", "key X 301",
                       "type", "type 1", "type 0d", "type 414z", "type 41 42", "type 00",
                       "camera 0 0 0 0 1 0 65", "camera 0 0 0 1 1 1 0", "camera nan 0 0 1 1 1 65",
                       "camera reset a", "camera 1 2 3 4 5 6 65 extra", "hud clear", "worldready 1",
                       "menu camera reset a", "menu camera", "menu camera 1 2 3 1 4 3 65",
                       "key CTRL+ 1", "key +UP 1", "key CTRL++UP 1", "key CTRL+UP+CTRL 1",
                       "key CTRL+up 2", "key CTRL+UP 0", "key CTRL+UP 301", "key CTRL+UP 1 2",
                       "key CTRL+UP,X 1", "menu CTRL+UP", "npc A+B",
                       "menu journal 1", "menu escape 1", "menu LEFT 2", "menu RIGHT 3", "menu journal open",
                       "menu WHEELDOWN 2", "menu WHEELUP 1", "menu WHEEL", "menu MOUSE_WHEELDOWN",
                       "menu SC_0", "menu SC_238", "menu SC_-1", "menu SC_1x", "menu SC_30 1",
                       "menu MOUSE_RIGHT 2", "menu MOUSE_UNKNOWN",
                       "menu mousemove 3", "menu mousemove 1 2 3", "menu mousemove -32769 10",
                       "startvideo 1-x 40 audio-only extra",
                       "sense", "sense scan all 1500 120 20 0 extra",
                       "save", "save 0", "save 21", "save -1", "save 2x", "save 1 2",
                       "save 20 overwrite now", "save 1 yes", "save 0 overwrite", "saveslots 1",
                       "overlay clear x", "overlay remove x y", "overlay set ! 0 0 1 000000 no",
                       "overlay set a 101 0 0 000000 x", "overlay set a 0 -1 0 000000 x",
                       "overlay set a 0 0 600001 000000 x", "overlay set a 0 0 0 000000 a\nquit",
                       "advance 1 1", "state 1", "npc A.B", "global A;B", "shot ../x", "write 1",
                       "startvideo", "startvideo 1-/file 40", "startvideo 1-.. 60",
                       "startvideo 1-x 61", "startvideo CON 60", "stopvideo x",
                       "startvideo 1-x 60 other", "startvideo 1-x", "startvideo 1-x 60 audio audio",
                       "startvideo 1-x 60 audio extra", "startvideo 1-x audio", "startvideo 1-x 59 audio",
                       "give ITEM -1", "give ITEM 10001", "walk WP 0", "talk", "choose X Y", "skip 1",
                       "offers", "offers DIA_A extra", "journal A.B", "journal A B",
                       "play 1", "setglobal FOO", "setglobal A.B 1", "setglobal X 2147483648", "setglobal X 0 1",
                       "globalat FLAGS", "globalat FLAGS 0 1", "globalat FLAGS -1", "globalat FLAGS 4095",
                       "setglobalat FLAGS 0", "setglobalat A.B 0 1", "setglobalat X 0 2147483648", "setglobalat X 0 1 2",
                       "hithero", "hithero WOLF 10", "hithero WOLF 0 EDGE", "hithero WOLF 10 INVALID",
                       "hithero WOLF 10 EDGE 2", "hithero A.B 3 FALL", "hithero - 1000001 FIRE",
                       "text", "text 0a", "text 0", "text xx", "text 61 62",
                       "equip", "equip SWORD 1", "waituntil 24 0", "waituntil 1", "waituntil 0 60", "simulatekill A.B",
                       "goto WP 0", "goto WP 301", "simulatehit", "take HERB 3", "loot A.B", "useitem", "usemob X Y", "vob", "vob A B", "vob BAD.NAME",
                       "face 1", "face 0 NaN", "face 1 2 3", "face -1000001 3", "releasekeys W",
                       "place 1 2", "place 1 2 3 4", "move 0 0 -1", "place 0 NaN 0"}) {
        try { parse(input); return 2; } catch (const std::invalid_argument&) {}
    }
    return 0;
}

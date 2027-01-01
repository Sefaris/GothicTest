#include "Protocol.hpp"
#include "PublicFixture.hpp"
#include "CommandBuffer.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace gothicTest {
namespace {

int number(const std::string& s, int low, int high) {
    int value = 0;
    const auto end = s.data() + s.size();
    auto result = std::from_chars(s.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value < low || value > high)
        throw std::invalid_argument("Number out of range");
    return value;
}

void validate(const std::string& name) {
    if (name.empty() || name.size() > 96 ||
        name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string::npos)
        throw std::invalid_argument("Invalid identifier");
}

} // namespace

Command parse(const std::string& line) {
    if (line.size() > maxCommandBytes) throw std::invalid_argument("Command too long");
    std::istringstream input(line);
    std::string op, arg, count, extra;
    input >> op >> arg >> count;
    if (op == "npcframe") {
        Command result{Action::NpcFrame};
        const auto add = [&](const std::string& key) {
            validate(key);
            if (std::find(result.keys.begin(), result.keys.end(), key) != result.keys.end())
                throw std::invalid_argument("Duplicate NPC instance");
            result.keys.push_back(key);
        };
        add(arg);
        if (!count.empty()) add(count);
        while (input >> extra) add(extra);
        return result;
    }
    if (op == "overlay") {
        Command result{Action::Overlay, arg};
        if (arg == "clear" && count.empty()) return result;
        auto& label = result.label;
        if (count.empty() || count.size() > 16 ||
            count.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos)
            throw std::invalid_argument("Invalid overlay ID");
        label.id = count;
        if (arg == "remove" && !(input >> extra)) return result;
        std::string x, y, ttl, rgb;
        if (arg != "set" || !(input >> x >> y >> ttl >> rgb) || rgb.size() != 6 ||
            rgb.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos || input.get() != ' ')
            throw std::invalid_argument("Expected overlay set ID X Y TTL RRGGBB TEXT");
        label.x = number(x, 0, 100);
        label.y = number(y, 0, 100);
        label.ttl = number(ttl, 0, 600000);
        label.rgb = std::stoul(rgb, nullptr, 16);
        std::getline(input, label.text, '\0');
        if (!input.eof() || label.text.size() > 64 || label.text.find_first_not_of(' ') == std::string::npos ||
            std::any_of(label.text.begin(), label.text.end(), [](unsigned char ch) { return ch < 32 || ch == 127; }))
            throw std::invalid_argument("Expected printable overlay text up to 64 UTF-8 bytes");
        return result;
    }
    if (op == "testfixture") {
        if (!validFixtureName(arg) || !count.empty())
            throw std::invalid_argument("Expected testfixture NAME (lowercase letters, digits, hyphen)");
        return {Action::TestFixture, arg};
    }
    if (op == "virtualmouse") {
        if (arg != "world" && arg != "menu" && arg != "paused")
            throw std::invalid_argument("Expected virtual mouse surface world, menu or paused");
        Command result{Action::VirtualMouse, arg};
        if (count != "move" && count != "drag" && count != "click")
            throw std::invalid_argument("Expected virtual mouse move, drag or click");
        result.number = count == "move" ? 0 : 1;
        std::string dx, dy;
        while (input >> dx) {
            if (!(input >> dy) || result.deltas.size() >= 6)
                throw std::invalid_argument("Expected up to six mouse delta pairs");
            result.deltas.push_back({number(dx, -32768, 32767), number(dy, -32768, 32767)});
        }
        if ((count == "move" && result.deltas.size() != 1) ||
            (count == "click") != result.deltas.empty())
            throw std::invalid_argument("Unexpected virtual mouse delta count");
        return result;
    }
    if (op == "commandcard" && line.rfind("commandcard ", 0) == 0 && !arg.empty()) {
        auto label = line.substr(12);
        if (label.size() > 100 || !std::all_of(label.begin(), label.end(), [](unsigned char ch) {
            return ch >= 32 && ch <= 126;
        })) throw std::invalid_argument("Invalid command label");
        return {Action::CommandCard, label};
    }
    if (op == "sense" && !arg.empty()) {
        Command result{Action::Live, arg};
        if (!count.empty()) result.keys.push_back(count);
        while (input >> extra) result.keys.push_back(extra);
        if (result.keys.size() > 5) throw std::invalid_argument("Too many live arguments");
        return result;
    }
    const bool titleCamera = op == "menu" && arg == "camera";
    if (op == "camera" || titleCamera) {
        if (arg == "reset" && count.empty()) return {Action::ResetCamera};
        if (titleCamera && count == "reset") {
            if (input >> extra) throw std::invalid_argument("Too many arguments");
            return {Action::Menu, "resetCamera", 1};
        }
        std::istringstream values(line);
        values >> op;
        if (titleCamera) values >> arg;
        Command command = titleCamera ? Command{Action::Menu, "camera", 1} : Command{Action::Camera};
        auto& p = command.pose;
        for (auto& value : p) {
            std::string part;
            if (!(values >> part)) throw std::invalid_argument("Expected camera position, target and FOV");
            auto end = part.data() + part.size();
            const auto result = std::from_chars(part.data(), end, value);
            if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value) || std::abs(value) > 1000000)
                throw std::invalid_argument("Invalid camera coordinate");
        }
        if ((p[0] == p[3] && p[2] == p[5]) || p[6] < 15 || p[6] > 110 || values >> extra)
            throw std::invalid_argument("Expected a nonvertical camera direction and FOV 15..110");
        return command;
    }
    if (op == "loadframes") {
        const int slot = number(arg, 0, 20);
        Command command{slot ? Action::Load : Action::NewGame, {}, slot};
        std::string option;
        input >> option;
        if ((!option.empty() && option != "video") || input >> extra)
            throw std::invalid_argument("Expected loadframes SLOT TARGETS [video]");
        command.recordLoading = option == "video";
        if (count != "-") {
            std::size_t start = 0;
            while (true) {
                const auto end = count.find(',', start);
                const int target = number(count.substr(start, end - start), 0, 100);
                auto& targets = command.loadingTargets;
                if (targets.size() == 8 || (!targets.empty() && target <= targets.back()))
                    throw std::invalid_argument("Expected up to eight increasing percentages");
                targets.push_back(target);
                if (end == std::string::npos) break;
                start = end + 1;
            }
        } else if (!command.recordLoading) {
            throw std::invalid_argument("Missing loading capture targets");
        }
        return command;
    }
    if (op == "startvideo") {
        std::string option;
        input >> option;
        if (arg.empty() || arg.size() > 96 || arg[0] < '0' || arg[0] > '9' ||
            arg.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-") != std::string::npos ||
            (count != "40" && count != "60") ||
            (!option.empty() && option != "audio" && option != "audio-only") || input >> extra)
            throw std::invalid_argument("Expected startvideo NAME 40|60 [audio|audio-only]");
        Command command{Action::StartVideo, arg, number(count, 40, 60)};
        command.audio = !option.empty();
        command.video = option != "audio-only";
        return command;
    }
    if (op == "globalat" || op == "setglobalat") {
        validate(arg);
        Command command{op == "globalat" ? Action::Global : Action::SetGlobal, arg};
        // zCPar_Symbol stores the element count in 12 bits.
        command.element = number(count, 0, 4094);
        if (op == "setglobalat") {
            std::string value;
            input >> value;
            command.number = number(value, INT32_MIN, INT32_MAX);
        }
        if (input >> extra) throw std::invalid_argument("Too many arguments");
        return command;
    }
    if (op == "hithero") {
        if (arg != "-") validate(arg);
        Command command{Action::HitHero, arg == "-" ? "" : arg, number(count, 1, 1000000)};
        std::string type;
        if (!(input >> type) || input >> extra)
            throw std::invalid_argument("Expected hithero ATTACKER DAMAGE TYPE");
        static constexpr struct { const char* name; DamageType value; } types[] = {
            {"BARRIER", DamageType::Barrier}, {"BLUNT", DamageType::Blunt}, {"EDGE", DamageType::Edge},
            {"FIRE", DamageType::Fire}, {"FLY", DamageType::Fly}, {"MAGIC", DamageType::Magic},
            {"POINT", DamageType::Point}, {"FALL", DamageType::Fall}
        };
        for (const auto& entry : types) if (type == entry.name) {
            command.damageType = entry.value;
            return command;
        }
        throw std::invalid_argument("Unknown damage type: " + type);
    }
    if (op == "place" || op == "move") {
        std::string third;
        input >> third;
        if (input >> extra) throw std::invalid_argument("Too many coordinates");
        const auto coord = [](const std::string& value) { return number(value, -1000000, 1000000); };
        if (op == "place") return {Action::Place, {}, coord(count), coord(arg), coord(third)};
        return {Action::Walk, {}, number(third, 30, 1000), coord(arg), coord(count)};
    }
    if (op == "mousemove" || (op == "menu" && arg == "mousemove")) {
        const bool menu = op == "menu";
        if (menu) {
            arg = count;
            if (!(input >> count)) throw std::invalid_argument("Expected menu mousemove DX DY");
        }
        if (input >> extra) throw std::invalid_argument("Too many arguments");
        return {menu ? Action::Menu : Action::MouseMove, menu ? "mousemove" : "", menu ? 1 : 0,
            number(arg, -32768, 32767), number(count, -32768, 32767)};
    }
    if (input >> extra) throw std::invalid_argument("Too many arguments");
    if (op == "menu") {
        if (arg == "advance") return {Action::Menu, arg, number(count, 1, 300)};
        if (count.empty() && arg.compare(0, 3, "SC_") == 0) {
            const int code = number(arg.substr(3), 1, 0xed);
            return {Action::Menu, "SC_" + std::to_string(code), 2};
        }
        if (count.empty() && (arg == "open" || arg == "pause" || arg == "escape" || arg == "journal" ||
            arg == "UP" || arg == "DOWN" || arg == "LEFT" || arg == "RIGHT" ||
            arg == "MOUSE_LEFT" || arg == "MOUSE_MIDDLE" || arg == "MOUSE_RIGHT" ||
            arg == "WHEELUP" || arg == "WHEELDOWN" || arg == "ENTER" || arg == "ESC"))
            return {Action::Menu, arg, 2};
        throw std::invalid_argument("Expected menu open|pause|escape|journal|UP|DOWN|LEFT|RIGHT|WHEELUP|WHEELDOWN|ENTER|ESC|SC_CODE|MOUSE_LEFT|MOUSE_MIDDLE|MOUSE_RIGHT|advance FRAMES");
    }
    if (op == "face") return {Action::Face, {}, 0, number(arg, -1000000, 1000000), number(count, -1000000, 1000000)};
    if (op == "releasekeys" && arg.empty()) return {Action::ReleaseKeys};
    if (op == "waituntil")
        return {Action::WaitUntil, {}, number(arg, 0, 23) * 60 + number(count, 0, 59)};
    if (op == "goto") {
        validate(arg);
        return {Action::Goto, arg, count.empty() ? 60 : number(count, 1, 300)};
    }
    if (op == "key") {
        Command command{Action::Key, arg, number(count, 1, 300)};
        std::size_t start = 0;
        for (;;) {
            const auto end = arg.find('+', start);
            const auto key = arg.substr(start, end - start);
            validate(key);
            auto& keys = command.keys;
            if (std::find(keys.begin(), keys.end(), key) != keys.end())
                throw std::invalid_argument("Duplicate key");
            keys.push_back(key);
            if (end == std::string::npos) break;
            start = end + 1;
        }
        return command;
    }
    if (op == "give" || op == "walk") {
        validate(arg);
        if (op == "give") return {Action::Give, arg, number(count, 1, 10000)};
        return {Action::Walk, arg, number(count, 30, 1000)};
    }
    static const struct { const char* name; Action action; } transfers[] = {
        {"buy",Action::TradeBuy}, {"sell",Action::TradeSell},
        {"offer",Action::TradeOffer}, {"request",Action::TradeRequest}
    };
    for (const auto& entry : transfers) if (op == entry.name) {
        validate(arg);
        return {entry.action, arg, number(count, 1, 10000)};
    }
    if (op == "setglobal") {
        validate(arg);
        return {Action::SetGlobal, arg, number(count, INT32_MIN, INT32_MAX)};
    }
    if (op == "save" && count == "overwrite") return {Action::Save, count, number(arg, 1, 20)};
    if (!count.empty()) throw std::invalid_argument("Unexpected argument");
    if (op == "type" || op == "text") {
        if (arg.empty() || arg.size() % 2)
            throw std::invalid_argument("Expected hex encoded text");
        std::string value;
        for (size_t i = 0; i < arg.size(); i += 2) {
            unsigned byte = 0;
            const auto part = arg.data() + i;
            const auto parsed = std::from_chars(part, part + 2, byte, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != part + 2 || byte < 32 || byte == 127)
                throw std::invalid_argument("Invalid input text");
            value += static_cast<char>(byte);
        }
        return {op == "type" ? Action::Type : Action::Text, value};
    }
    if (op == "hud" && (arg == "show" || arg == "hide")) return {Action::Hud, arg};
    if (op == "mousewheel") {
        if (arg == "UP") return {Action::MouseWheel, {}, 1};
        if (arg == "DOWN") return {Action::MouseWheel, {}, -1};
        throw std::invalid_argument("Expected mousewheel UP|DOWN");
    }
    if (op == "inventory") {
        if (arg.empty()) return {Action::InventorySelected};
        validate(arg);
        return {Action::InventorySelect, arg};
    }
    if (op == "save") return {Action::Save, {}, number(arg, 1, 20)};
    if (op == "load") return {Action::Load, {}, number(arg, 1, 20)};
    if (op == "loadshot") return {Action::LoadingShot, {}, number(arg, 0, 7)};
    if (op == "advance") return {Action::Advance, {}, number(arg, 1, 300)};
    if (op == "journal") {
        if (!arg.empty()) validate(arg);
        return {Action::Journal, arg};
    }
    static const struct { const char* name; Action action; } named[] = {
        {"keydown",Action::KeyDown}, {"keyup",Action::KeyUp},
        {"vob",Action::Vob}, {"npc",Action::Npc}, {"item",Action::Item}, {"global",Action::Global},
        {"distance",Action::Distance}, {"talk",Action::Talk},
        {"choose",Action::Choose}, {"knows",Action::Knows}, {"offers",Action::Offers},
        {"equip",Action::Equip}, {"simulatekill",Action::SimulateKill},
        {"simulatehit",Action::SimulateHit}, {"take",Action::Take}, {"loot",Action::Loot},
        {"useitem",Action::UseItem}, {"usemob",Action::UseMob}
    };
    for (const auto& entry : named) if (op == entry.name) {
        validate(arg);
        return {entry.action, arg};
    }
    if (!arg.empty()) throw std::invalid_argument("Unexpected argument");
    if (op == "stock") return {Action::TradeStock};
    if (op == "accepttrade") return {Action::TradeAccept};
    if (op == "resettrade") return {Action::TradeReset};
    if (op == "closetrade") return {Action::TradeClose};
    if (op == "newgame") return {Action::NewGame};
    if (op == "saveslots") return {Action::SaveSlots};
    if (op == "shot") return {Action::Shot};
    if (op == "stopvideo") return {Action::StopVideo};
    if (op == "state") return {Action::State};
    if (op == "worldready") return {Action::WorldReady};
    if (op == "skip") return {Action::Skip};
    if (op == "skipline") return {Action::SkipLine};
    if (op == "quit") return {Action::Quit};
    if (op == "play") return {Action::Play};
    throw std::invalid_argument("Unknown command");
}

std::string quote(const std::string& text) {
    std::string out = "\"";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (c < 32) {
            constexpr char hex[] = "0123456789abcdef";
            out += "\\u00";
            out += hex[c >> 4];
            out += hex[c & 15];
        } else out += char(c);
    }
    return out + '"';
}

} // namespace gothicTest

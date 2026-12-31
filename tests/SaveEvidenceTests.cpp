#include "SaveEvidence.hpp"
#include <cassert>
#include <chrono>

using namespace gothicTest;
namespace fs = std::filesystem;
int main() {
    assert(regularSlots(21, true) == 15 && regularSlots(21, false) == 20);
    assert(regularSlots(8, false) == 7);
    const auto path = fs::temp_directory_path() / ("gt-slot-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(fs::create_directory(path));
    const auto rejected = [](const SaveEvidence& state, bool overwrite) {
        try { state.requireWrite(overwrite); }
        catch (const std::runtime_error&) { return true; }
        return false;
    };
    inspectSave(path, false, "").requireWrite(false);
    assert(rejected(inspectSave(path, true, "stale"), true));
    std::ofstream(path / "SAVEINFO.SAV") << "\tTitle=string:GothicTest slot 1\n";
    assert(rejected(inspectSave(path, false, ""), true));
    assert(rejected(inspectSave(path, true, "GothicTest slot 1"), true));
    std::ofstream(path / "SAVEHDR.SAV") << "header";
    std::ofstream(path / "SAVEDAT.SAV") << "state";
    assert(rejected(inspectSave(path, true, "other"), true));
    const auto first = inspectSave(path, true, "GothicTest slot 1");
    assert(rejected(first, false));
    first.requireWrite(true);
    std::ofstream(path / "SAVEDAT.SAV") << "new state";
    assert(first.revision != inspectSave(path, true, "GothicTest slot 1").revision);
    fs::remove_all(path);
}

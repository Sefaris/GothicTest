#include "VirtualMouse.hpp"
#include <cassert>
#include <stdexcept>
using namespace gothicTest;
using GT_VARIANT::PointerSource;

int main() {
    unsigned id = 0;
    {
        PointerSample sample{1, 0, 0, false};
        sample.focused = false;
        Command command{Action::VirtualMouse, "world"};
        const auto result = pointerReceipt(command, false, false, {sample}, {"{}"}, true);
        assert(result.json.find("\"scope\":\"owned-live\"") != std::string::npos);
        assert(result.json.find("\"focused\":false") != std::string::npos);
        assert(result.json.find("\"sessionOwned\":true") != std::string::npos);
    }
    {
        PointerSource source{&id, nullptr};
        PointerSample first{1, 17, -8, true}, next{2, -2, 0, false};
        bool focus = true;
        auto readSample = [&] { return PointerSource::observe(&id, [&](void*) { return focus; }); };
        assert(!readSample());
        {
            PointerSource::Bind scope(source);
            source.refreshing = &first;
            assert(!readSample());
            source.refreshing = nullptr;
            source.sample = &first;
            assert(!PointerSource::observe(&next, [](void*) { return true; }));
            float x = 0, y = 0, wheel = 1;
            readSample()->readPosition(x, y, wheel);
            assert(x == 17 && y == -8 && wheel == 0 && !first.delivered());
            assert(readSample()->readLeft() && first.delivered());
            source.sample = &next;
            assert(!next.delivered() && !readSample()->readLeft());
            focus = false;
            assert(!readSample() && source.cancelled);
            focus = true;
            assert(!readSample() && !next.positionReads);
        }
        assert(!readSample() && !source.sample && !source.refreshing);
    }
    auto read = [](PointerSample& s) { ++s.positionReads; ++s.leftReads; };
    auto polls = pointerGesture(id, false, {{17, 0}}, [](PointerSample&) {});
    assert(polls.size() == 1 && polls[0].id == 1 && !polls[0].delivered());
    polls = pointerGesture(id, true, {{-248, -56}, {28, -25}}, read);
    assert(polls.size() == 4 && polls[0].id == 2 && polls[0].left && polls[0].dx == 0);
    assert(polls[1].dx == -248 && polls[1].dy == -56 && polls[1].delivered());
    assert(polls[2].left && polls[2].dy == -25 && !polls[3].left && polls[3].dx == 0);
    polls = pointerGesture(id, true, {{17, 0}}, [](PointerSample& s) { ++s.positionReads; });
    assert(polls.size() == 2 && !polls.back().left && !polls.front().delivered());
    polls = pointerGesture(id, true, {{1, 0}, {2, 0}}, [&](PointerSample& s) {
        if (s.dx != 1) read(s);
    });
    assert(polls.size() == 3 && !polls[1].delivered() && !polls[2].left);
    polls = pointerGesture(id, true, {}, read);
    assert(polls.size() == 2 && polls[0].left && !polls[1].left);
    for (bool initial : {false, true}) {
        for (int fail = 0; fail < 4; ++fail) {
            bool enabled = initial, same = true;
            int calls = 0;
            PointerSource source{&id, nullptr};
            try {
                auto before = isolatedMouse([&] { return same; }, [&] { assert(same); return enabled; },
                    [&](bool value) { assert(same); ++calls; if (fail != 2) enabled = value; }, [&] {
                        assert(!enabled);
                        PointerSource::Bind scope(source);
                        assert(PointerSource::active(&id) == &source && !PointerSource::active(&enabled));
                        if (fail == 1) throw std::runtime_error("focus lost");
                        if (fail == 3) same = false;
                    });
                assert(before == initial && (fail == 0 || (fail == 2 && !initial)));
            } catch (const std::runtime_error&) {
                assert(fail == 1 || (fail == 2 && initial) || fail == 3);
            }
            assert(!PointerSource::current && (!same || enabled == initial));
            assert(calls == (initial ? (fail == 2 || fail == 3 ? 1 : 2) : 0));
        }
    }
}

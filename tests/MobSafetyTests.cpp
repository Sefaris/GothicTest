#include "MobSafety.hpp"
#include "MobInputTrace.hpp"
#include "DocumentModal.hpp"
#include <cassert>
#include <initializer_list>
int main() {
    using namespace gothicTest;
    static_assert(matchesRavenMobDownBytes(ravenMobDownBytes, sizeof ravenMobDownBytes));
    const unsigned char wrong[] = {0x6a,0x04,0x89,0x44,0x24,0x1c,0xff,0x52,0x05};
    assert(!matchesRavenMobDownBytes(wrong, sizeof wrong));
    assert(!matchesRavenMobDownBytes(nullptr, sizeof wrong));
    assert(!matchesRavenMobDownBytes(ravenMobDownBytes, 8));
    for (bool active : {false,true}) for (bool own : {false,true}) for (bool supported : {false,true}) {
        assert(mobReadAtVerifiedSite(ravenMobDownReturn, active, own, supported) == (active && own && supported));
        assert(!mobReadAtVerifiedSite(ravenMobDownReturn + 1, active, own, supported));
    }
    MobInputTrace trace;
    trace.beginFrame(); trace.read(false); trace.finishFrame(0.025f);
    assert(trace.reads == 0 && trace.frames == 0);
    trace.beginFrame(); trace.read(true); trace.read(true); trace.finishFrame(0.025f);
    assert(trace.reads == 2 && trace.frames == 1 && trace.seconds > 0.024);
    trace.beginFrame(); trace.read(false); trace.finishFrame(0.025f);
    assert(trace.reads == 2 && trace.frames == 1);
    int owner = 0, content = 0, other = 0;
    DocumentRevision revisions;
    DocumentObservation closed{true,false,false};
    DocumentObservation open{true,true,true,DocumentKind::Manager,&owner,&content};
    assert(!documentSaveBlocked(closed) && documentSaveBlocked(open));
    assert(!documentSaveBlocked({false,false,false}));
    assert(!revisions.accepts(open,7,1,1,1)); // no prior observation
    const unsigned rev = revisions.update(open,7,10);
    assert(rev && revisions.accepts(open,7,rev,10,10));
    assert(!revisions.accepts(open,7,rev,10,11));
    auto foreign = open; foreign.content = &other;
    assert(!revisions.accepts(foreign,7,rev,11,11));
    auto covered = open; covered.top = false;
    const auto rev2 = revisions.update(covered,7,12);
    assert(documentSaveBlocked(covered) && !revisions.accepts(covered,7,rev2,12,12));
    assert(!revisions.accepts(open,8,rev2,12,12));
    using gothicTest::mobSaveBlocked;
    assert(mobSaveBlocked(true, 0));
    for (int body : {11, 12, 15, 16, 16 | 32}) assert(mobSaveBlocked(false, body));
    for (int body : {0, 1, 2, 4}) assert(!mobSaveBlocked(false, body));
}

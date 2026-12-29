#pragma once
#include "Engine.hpp"
#include "ItemPlacement.hpp"

namespace GT_API { class oCItem; class zCVob; template<class T> class zCArray; }
namespace gothicTest::GT_VARIANT {
// The host is borrowed only until the current synchronous observation ends.
// Do not persist or serialize it. It is used solely to mask unseen links.
struct ItemSample {
    ItemFacts facts;
    GT_API::zCVob* host = nullptr;
};

inline constexpr float hostMargin = 350.f;
class LiveItems {
    ItemIndex<GT_API::zCVob> index_;
    void addHost(GT_API::zCVob* host);
public:
    void track(GT_API::zCVob* item) { index_.track(item); }
    void collect(GT_API::zCArray<GT_API::zCVob*>& vobs);
    ItemSample sample(GT_API::oCItem* item);
};
ItemSample inspectWorldItem(GT_API::oCItem* item);
} // namespace gothicTest::GT_VARIANT

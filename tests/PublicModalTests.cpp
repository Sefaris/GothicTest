#include "PublicModal.hpp"
#include <cassert>
#include <thread>

using gothicTest::PublicModal;

int main() {
    PublicModal panel;
    PublicModal::report(2);
    assert(!panel.current(1, 1));
    {
        PublicModal::Render render(panel, 1, 1);
        std::thread([] { PublicModal::report(1); }).join();
        PublicModal::report(99);
        assert(!panel.current(1, 1));
        PublicModal::report(2);
    }
    PublicModal::report(1);
    assert(panel.current(1, 1) == 2);
    assert(!panel.current(2, 1) && !panel.current(1, 2));
    {
        PublicModal::Render render(panel, 1, 2);
        assert(!panel.current(1, 2));
        PublicModal::report(2);
        PublicModal::report(2);
        assert(panel.current(1, 2) == 1);
    }
    {
        PublicModal::Render render(panel, 0, 3);
        PublicModal::report(2);
        assert(!panel.current(0, 3));
    }
    int provider = 0, other = 0;
    PublicModal::Back back;
    {
        PublicModal::Render render(panel, 3, 10);
        PublicModal::reportScopedBack(&provider);
    }
    assert(panel.current(3, 10) == 3);
    assert(!panel.armBack(back, 2, 10));
    assert(!panel.armBack(back, 3, 9));
    assert(panel.armBack(back, 3, 10));
    assert(!PublicModal::takeBack(&provider));
    {
        PublicModal::Render render(panel, 3, 11, &back);
        assert(!PublicModal::takeBack(&other));
        assert(PublicModal::takeBack(&provider));
        assert(!PublicModal::takeBack(&provider));
        // Details-first Back may keep a panel open, independently reported.
        PublicModal::reportScopedBack(&provider);
    }
    assert(back.consumed && panel.current(3, 11) == 3);
    assert(!PublicModal::takeBack(&provider));
    assert(panel.armBack(back, 3, 11));
    {
        PublicModal::Render render(panel, 4, 12, &back);
        assert(!PublicModal::takeBack(&provider));
    }
    {
        PublicModal::Render render(panel, 3, 12);
        PublicModal::reportScopedBack(&provider);
        PublicModal::report(2);
    }
    assert(panel.current(3, 12) == 1 && !panel.armBack(back, 3, 12));
}

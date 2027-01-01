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
}

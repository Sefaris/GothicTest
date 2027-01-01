#include "PublicFixture.hpp"
#include "PublicPointer.hpp"
#include <cassert>
#include <string_view>
using namespace gothicTest;
int main() {
    PublicFixture fixture("practice-loot"), other("other");
    assert(!validFixtureName("FUNC arbitrary") && !validFixtureName("Foo") && !validFixtureName(""));
    assert(!PublicFixture::take("practice-loot"));
    {
        PublicFixture::Render render(&fixture);
        assert(!PublicFixture::take("other"));
        assert(!PublicFixture::complete("practice-loot", 1));
        assert(PublicFixture::take("practice-loot"));
        assert(!PublicFixture::take("practice-loot"));
        assert(!PublicFixture::complete("other", 1));
        assert(!PublicFixture::complete("practice-loot", 2));
        assert(std::string_view(fixture.status()) == "unconfirmed");
        { PublicFixture::Render nested(nullptr); assert(!PublicFixture::take("practice-loot")); }
        assert(PublicFixture::complete("practice-loot", 1));
        assert(!PublicFixture::complete("practice-loot", 0));
    }
    assert(std::string_view(fixture.status()) == "accepted");
    assert(!PublicFixture::take("practice-loot"));
    { PublicFixture::Render render(&other); assert(PublicFixture::take("other")); assert(PublicFixture::complete("other", 0)); }
    assert(std::string_view(other.status()) == "rejected");
    PublicFixture missing("absent");
    { PublicFixture::Render render(&missing); assert(!PublicFixture::take("other")); }
    assert(std::string_view(missing.status()) == "unsupported");
    assert(!PublicPointer::armed());
    { PublicPointer::Render armed([] { return true; }); assert(PublicPointer::armed());
      { PublicPointer::Render cancelled([] { return false; }); assert(!PublicPointer::armed()); }
      assert(PublicPointer::armed()); }
    assert(!PublicPointer::armed());
}

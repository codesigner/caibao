#include "companion/navigation.h"

#include <cassert>
#include <initializer_list>

using namespace companion;

int main() {
    Page page = Page::Home;
    for (Page expected : {Page::Focus, Page::Assistant, Page::Hanzi, Page::Music, Page::Home}) {
        const Page next = Adjacent(page, Swipe::Left);
        assert(next == expected && Adjacent(next, Swipe::Right) == page);
        page = next;
    }

    RotationNavigation nav;
    constexpr auto battery = Power::Battery;
    constexpr auto up = Orientation::Upright;
    constexpr auto right = Orientation::Right;
    assert(!nav.Update(0, Power::Usb, up, false));
    assert(!nav.Update(900, Power::Usb, right, false));
    assert(!nav.Update(1000, battery, right, false));
    assert(!nav.Update(1100, battery, up, false));
    assert(!nav.Update(1699, battery, up, false));
    assert(nav.Update(1700, battery, up, false) == Page::Home);
    assert(!nav.Update(3000, battery, up, false));

    // Jitter, writing and flat placement must discard pending turns.
    assert(!nav.Update(3100, battery, right, false));
    assert(!nav.Update(3600, battery, up, false));
    assert(!nav.Update(3700, battery, right, false));
    assert(!nav.Update(3800, battery, right, false));
    assert(!nav.Update(4400, battery, right, true));
    assert(!nav.Update(5100, battery, up, false));
    assert(!nav.Update(5200, battery, right, false));
    assert(!nav.Update(5800, battery, std::nullopt, false));
    assert(!nav.Update(6500, battery, right, false));
    assert(!nav.Update(6600, Power::Unknown, up, false));
    assert(!nav.Update(7400, battery, up, false));

    assert(!nav.Update(7500, battery, right, false));
    assert(nav.Update(8100, battery, right, false) == Page::Focus);
    assert(!nav.Update(8200, battery, Orientation::Inverted, false));
    assert(nav.Update(8800, battery, Orientation::Inverted, false) == Page::Hanzi);
    assert(!nav.Update(UINT32_MAX - 299, battery, Orientation::Left, false));
    assert(!nav.Update(299, battery, Orientation::Left, false));
    assert(nav.Update(300, battery, Orientation::Left, false) == Page::Music);
}

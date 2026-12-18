#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdlib>
#include "alarm/rtc.h"

using namespace caibao::alarm;
int main() {
    setenv("TZ", "UTC0", 1);
    tzset();
    const auto fri = DecodeClock({0, 0, 0x07, 0x18, 5, 0x12, 0x26});
    assert(ClockText(fri) == "12-18 07:00");
    assert(!DecodeClock({0x80, 0, 0x07, 0x18, 5, 0x12, 0x26}));
    assert(!DecodeClock({0, 0, 0x07, 0x31, 5, 0x02, 0x26}));
    assert(!DecodeClock({0, 0, 0x1a, 0x18, 5, 0x12, 0x26}));
    assert(!DecodeClock({0, 0, 0x07, 0x18, 5, 0x12, 0x00}));
    const auto last_day = DecodeClock({0, 0x59, 0x23, 0x31, 4, 0x12, 0x26});
    Book boundary;
    assert(boundary.Set(0, 0, Repeat::Daily, last_day));
    assert(ClockText(boundary.Next()) == "01-01 00:00");
    assert(boundary.Advance(last_day + 60) == 1);
    assert(!boundary.Advance(last_day) && !boundary.Advance(last_day + 60));
    const auto leap = DecodeClock({0, 0x59, 0x23, 0x28, 1, 0x02, 0x28});
    assert(boundary.Set(1, 0, Repeat::Once, leap) == 1);
    assert(ClockText(boundary.Next()) == "02-29 00:00");
    Book b;
    assert(!b.Set(0, 420, Repeat::Once, 0));
    assert(!b.Set(0, 1440, Repeat::Once, fri));
    int one = b.Set(0, 421, Repeat::Once, fri);
    int work = b.Set(0, 421, Repeat::Weekdays, fri);
    assert(one && work && one != work && b.Valid());
    assert(b.Next() == fri + 60 && !b.Advance(fri + 59));
    auto slots = b.Advance(fri + 61);
    assert(slots == 3 && b.Advance(fri + 62) == 0);
    assert(ClockText(b.Next()) == "12-21 07:01");
    b.Resolve(slots, fri + 61, true);
    assert(b.Next() == fri + 361 && !b.Advance(fri + 359));
    Book reboot = b;
    assert(reboot.Advance(fri + 361) == 3);
    reboot.Resolve(slots, fri + 361, false);
    assert(!reboot.Find(one) && reboot.Find(work));
    assert(reboot.Modify(work, "skip", fri + 362));
    assert(ClockText(reboot.Next()) == "12-22 07:01");
    assert(reboot.Modify(work, "pause", fri + 362) && !reboot.Next());
    assert(reboot.Modify(work, "resume", fri + 362));
    assert(ClockText(reboot.Next()) == "12-21 07:01");
    assert(reboot.Set(work, 480, Repeat::Daily, fri, true) == work);
    assert(ClockText(reboot.Next()) == "12-19 08:00");
    assert(!reboot.Advance(fri + 2 * 86400) && ClockText(reboot.Next()) == "12-20 08:00");
    assert(reboot.Modify(work, "delete", fri) && !reboot.Next());
    assert(!reboot.Modify(work, "delete", fri));
    for (int i = 0; i < 8; ++i)
        assert(reboot.Set(0, 420, Repeat::Once, fri));
    assert(!reboot.Set(0, 420, Repeat::Once, fri));
    assert(!reboot.Advance(fri + 86400 + 60) && !reboot.Next());
    assert(reboot.Valid());
    reboot.entries[0].minute = 1440;
    assert(!reboot.Valid());
}

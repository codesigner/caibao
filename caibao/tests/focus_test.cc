#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include "focus/timer.h"

using caibao::FocusTimer;
using Phase = FocusTimer::Phase;

int main() {
    FocusTimer timer;
    constexpr int64_t minute = 60000;
    constexpr int64_t start = 4294967000LL;
    assert(!timer.Pause(0) && !timer.Resume(0));
    assert(!timer.Start(0, {0, 1}) && !timer.Start(0, {5, 13}));
    assert(!timer.Start(0, {25, 1, 0, 1}) && !timer.Start(0, {25, 1, 1, 61}));
    assert(timer.Start(start, {20, 3}));
    assert(!timer.Start(start + 1));
    assert(timer.Pause(start + 1234));
    assert(!timer.Pause(start + 1235));
    assert(timer.Remaining(start + minute) == 20 * minute - 1234);
    assert(timer.Resume(start + minute + 1234));
    assert(!timer.Resume(start + minute + 1235));
    assert(!timer.Update(start + 21 * minute - 1));
    assert(timer.Update(start + 21 * minute));
    assert(timer.phase() == Phase::ShortBreak && timer.completed() == 1);
    assert(timer.Update(start + 51 * minute + 100));
    assert(timer.phase() == Phase::Work &&
           timer.Remaining(start + 51 * minute + 100) == 20 * minute - 100);
    assert(timer.Update(start + 71 * minute));
    assert(timer.phase() == Phase::Done && timer.completed() == 3);
    assert(!timer.Update(start + 80 * minute) && !timer.active());
    assert(timer.Start(0, {1, 5, 1, 2}));
    assert(timer.Update(7 * minute) && timer.phase() == Phase::LongBreak);
    assert(timer.Pause(8 * minute) && timer.Resume(10 * minute));
    assert(timer.Update(11 * minute) && timer.phase() == Phase::Work);
    assert(timer.Update(12 * minute) && timer.phase() == Phase::Done);
    assert(timer.Start(0, {1, 1}));
    assert(!timer.Pause(minute) && timer.phase() == Phase::Done);
    assert(timer.Start(0));
    assert(timer.Pause(1));
    timer.Stop();
    assert(!timer.paused() && !timer.active() && timer.completed() == 0);
    assert(timer.Start(0) && timer.Update(24 * 60 * minute) && timer.completed() == 4);
}

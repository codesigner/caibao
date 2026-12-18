#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include "hanzi/lesson.h"
using namespace caibao::hanzi;

int main() {
    constexpr unsigned counts[] = {9, 1, 2, 3, 2, 2, 3, 4, 8, 3, 3, 3, 3, 4, 5, 4, 3, 3};
    static_assert(std::size(counts) == std::size(words));
    Lesson lesson;
    assert(Find("树") == 0 && Find("树叶") == -1 && Find("") == -1);
    for (unsigned i = 0; i < std::size(words); ++i) {
        lesson.Start(i, 0);
        assert(Find(lesson.entry().word) == static_cast<int>(i));
        assert(lesson.count() == counts[i]);
        unsigned digits = 0;
        for (auto p = lesson.entry().path;; ++p) {
            if (*p && *p != ' ') {
                assert(*p >= '0' && *p <= '9');
                ++digits;
            } else {
                assert(digits >= 4 && digits % 2 == 0);
                if (!*p)
                    break;
                digits = 0;
            }
        }
        for (unsigned j = 1; j < counts[i]; ++j)
            assert(lesson.Advance(j * 900));
        assert(!lesson.Advance(20000));
    }
    lesson.Start(std::size(words), UINT32_MAX - 199);
    assert(!lesson.Advance(699) && lesson.Advance(700));
    lesson.paused = true;
    assert(!lesson.Advance(1600));
    lesson.paused = false;
    lesson.tracing = true;
    assert(!lesson.Advance(1600));
    lesson.Start(0, 0);
    lesson.speed = 2;
    assert(!lesson.Advance(449) && lesson.Advance(450));
    lesson.speed = 0;
    assert(!lesson.Advance(1949) && lesson.Advance(1950));
}

#pragma once
#include <cstdint>
#include <iterator>
#include <string_view>

namespace caibao::hanzi {
// Each pair is an (x,y) point on a 0..9 grid. Spaces separate strokes.
struct Entry {
    const char *word, *reading, *radical, *example, *path;
};
inline constexpr Entry words[] = {
    {"树", "shù", "木", "树叶", "0333 2029 231508 2435 42624638 4468 6393 818979 6475"},
    {"一", "yī", "一", "一个", "1595"},
    {"二", "èr", "二", "二月", "2272 0888"},
    {"三", "sān", "一", "三天", "2282 2474 0888"},
    {"十", "shí", "十", "十分", "1494 5159"},
    {"人", "rén", "人", "大人", "51453719 556789"},
    {"大", "dà", "大", "大树", "1494 51453719 556799"},
    {"木", "mù", "木", "木头", "1393 5059 53462608 53668898"},
    {"林", "lín", "木", "树林", "0333 2129 231607 2435 4393 6169 635638 637699"},
    {"土", "tǔ", "土", "土地", "2383 5158 1898"},
    {"上", "shàng", "一", "上山", "5158 5383 1898"},
    {"下", "xià", "一", "下雨", "1292 5259 5576"},
    {"口", "kǒu", "口", "门口", "2228 228288 2888"},
    {"日", "rì", "日", "日出", "2129 218189 2585 2989"},
    {"田", "tián", "田", "田地", "1119 119199 1595 5159 1999"},
    {"中", "zhōng", "丨", "中国", "1317 139397 1797 5059"},
    {"山", "shān", "山", "高山", "5158 141898 9499"},
    {"小", "xiǎo", "小", "小鸟", "515939 3417 7497"},
};
inline int Find(std::string_view word) {
    for (size_t i = 0; i < std::size(words); ++i)
        if (word == words[i].word)
            return static_cast<int>(i);
    return -1;
}
struct Lesson {
    unsigned index = 0, shown = 1, speed = 1;
    uint32_t last = 0;
    bool tracing = false, paused = false;
    const Entry& entry() const { return words[index]; }
    unsigned count() const {
        unsigned n = 1;
        for (auto p = entry().path; *p; ++p)
            n += *p == ' ';
        return n;
    }
    void Start(unsigned i, uint32_t now) {
        index = i % std::size(words);
        shown = 1;
        tracing = paused = false;
        last = now;
    }
    bool Advance(uint32_t now) {
        constexpr unsigned period[] = {1500, 900, 450};
        if (tracing || paused || shown >= count() || now - last < period[speed])
            return false;
        ++shown;
        last = now;
        return true;
    }
};
}  // namespace caibao::hanzi

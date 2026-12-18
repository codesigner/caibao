#pragma once

#include <array>
#include <cstdint>
#include <ctime>
#include <string>

namespace caibao::alarm {
enum class Repeat : uint8_t { Once, Daily, Weekdays };
struct Entry {
    int64_t next = 0;
    int64_t snooze = 0;
    int32_t id = 0;
    uint16_t minute = 0;
    Repeat repeat = Repeat::Once;
    uint8_t enabled = 0;
    bool Valid() const;
    int64_t Due() const;
    int64_t Following(int64_t after, bool tomorrow = false) const;
};

// Local wall-clock seconds, as supplied by XiaoZhi's OTA time sync.
struct Book {
    std::array<Entry, 8> entries{};
    int32_t next_id = 1;
    bool Valid() const;
    Entry* Find(int id);
    int Set(int id, int minute, Repeat repeat, int64_t now, bool tomorrow = false);
    bool Modify(int id, const std::string& action, int64_t now);
    int64_t Next() const;
    // Return a bit for every slot due this minute. Persist the advanced deadlines
    // before displaying the alarm so restarts cannot ring it twice.
    uint8_t Advance(int64_t now);
    void Resolve(uint8_t slots, int64_t now, bool snooze);
};
bool ClockValid(int64_t now);
std::string ClockText(int64_t when);
}  // namespace caibao::alarm

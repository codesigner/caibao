#include "alarm/book.h"
#include <algorithm>
#include <climits>

namespace caibao::alarm {
bool ClockValid(int64_t now) {
    return now >= 1735689600LL && now < 4102444800LL;  // 2025 through 2099
}
std::string ClockText(int64_t when) {
    time_t time = when;
    std::tm local{};
    char value[24];
    if (!ClockValid(when) || !localtime_r(&time, &local) ||
        !strftime(value, sizeof(value), "%m-%d %H:%M", &local))
        return "";
    return value;
}
bool Entry::Valid() const {
    return id >= 0 && minute < 1440 && repeat <= Repeat::Weekdays && enabled <= 1 &&
           (next == 0 || ClockValid(next)) && (snooze == 0 || ClockValid(snooze)) &&
           (id > 0 || (!enabled && !next && !snooze));
}
bool Book::Valid() const {
    if (next_id < 1)
        return false;
    for (auto& e : entries) {
        if (!e.Valid() || e.id >= next_id)
            return false;
        for (auto& other : entries)
            if (&e != &other && e.id && e.id == other.id)
                return false;
    }
    return true;
}
int64_t Entry::Due() const {
    if (!enabled)
        return 0;
    if (!snooze)
        return next;
    return next ? std::min(next, snooze) : snooze;
}
int64_t Entry::Following(int64_t after, bool tomorrow) const {
    if (!ClockValid(after))
        return 0;
    time_t t = after;
    std::tm today{};
    if (!localtime_r(&t, &today))
        return 0;
    for (int i = tomorrow ? 1 : 0; i <= 7; ++i) {
        auto day = today;
        day.tm_mday += i;
        day.tm_hour = minute / 60;
        day.tm_min = minute % 60;
        day.tm_sec = 0;
        day.tm_isdst = -1;
        time_t candidate = mktime(&day);
        if (candidate <= after || !ClockValid(candidate))
            continue;
        if (repeat == Repeat::Weekdays && (day.tm_wday == 0 || day.tm_wday == 6))
            continue;
        return candidate;
    }
    return 0;
}
Entry* Book::Find(int id) {
    for (auto& e : entries)
        if (e.id == id)
            return &e;
    return nullptr;
}
int Book::Set(int id, int minute, Repeat repeat, int64_t now, bool tomorrow) {
    if (id < 0 || minute < 0 || minute >= 1440 || repeat > Repeat::Weekdays || !ClockValid(now))
        return 0;
    auto* slot = Find(id);
    if (!slot || (!id && next_id == INT_MAX))
        return 0;
    Entry entry{};
    entry.id = id ? id : next_id;
    entry.minute = minute;
    entry.repeat = repeat;
    entry.enabled = 1;
    entry.next = entry.Following(now, tomorrow);
    if (!entry.next)
        return 0;
    if (!id)
        ++next_id;
    *slot = entry;
    return entry.id;
}
bool Book::Modify(int id, const std::string& action, int64_t now) {
    auto* entry = Find(id);
    if (!id || !entry)
        return false;
    if (action == "delete")
        *entry = {};
    else if (action == "pause" && entry->enabled)
        entry->enabled = 0;
    else if (action == "resume" && !entry->enabled) {
        auto next = entry->Following(now);
        if (!next)
            return false;
        entry->next = next;
        entry->snooze = 0;
        entry->enabled = 1;
    } else if (action == "skip" && entry->Due()) {
        if (entry->snooze)
            entry->snooze = 0;
        else if (entry->repeat != Repeat::Once)
            entry->next = entry->Following(entry->next);
        else
            return false;
        if (!entry->next)
            *entry = {};
    } else
        return false;
    return true;
}
int64_t Book::Next() const {
    int64_t first = 0;
    for (auto& e : entries)
        if (e.Due() && (!first || e.Due() < first))
            first = e.Due();
    return first;
}
uint8_t Book::Advance(int64_t now) {
    if (!ClockValid(now))
        return 0;
    uint8_t slots = 0;
    for (size_t i = 0; i < entries.size(); i++) {
        auto& e = entries[i];
        if (!e.Due() || e.Due() > now)
            continue;
        if (e.snooze && e.snooze <= now) {
            if (now - e.snooze < 60)
                slots |= 1u << i;
            e.snooze = 0;
        }
        if (e.next && e.next <= now) {
            if (now - e.next < 60)
                slots |= 1u << i;
            e.next = e.repeat == Repeat::Once ? 0 : e.Following(now);
        }
        if (!e.Due() && !(slots & (1u << i)))
            e = {};
    }
    return slots;
}
void Book::Resolve(uint8_t slots, int64_t now, bool snooze) {
    for (size_t i = 0; i < entries.size(); i++) {
        auto& e = entries[i];
        if (!e.id || !(slots & (1u << i)))
            continue;
        if (snooze)
            e.snooze = now + 300;
        else if (!e.Due())
            e = {};
    }
}
}  // namespace caibao::alarm

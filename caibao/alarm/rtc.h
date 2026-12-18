#pragma once

#include <array>
#include <cstdint>
#include <ctime>
#include "alarm/book.h"

namespace caibao::alarm {
using Registers = std::array<uint8_t, 7>;
inline uint8_t Bcd(int n) { return static_cast<uint8_t>((n / 10) * 16 + n % 10); }
inline int Decimal(uint8_t n) { return (n >> 4) * 10 + (n & 15); }

inline Registers EncodeClock(const std::tm& t) {
    return {Bcd(t.tm_sec),  Bcd(t.tm_min),     Bcd(t.tm_hour),      Bcd(t.tm_mday),
            Bcd(t.tm_wday), Bcd(t.tm_mon + 1), Bcd(t.tm_year - 100)};
}
inline time_t DecodeClock(const Registers& r) {
    // PCF85063A registers 04h..0Ah. OS=1 invalidates the time.
    if (r[0] & 0x80 || r[4] > 6)
        return 0;
    for (auto b : r)
        if ((b & 15) > 9 || (b >> 4) > 9)
            return 0;
    std::tm t{};
    t.tm_sec = Decimal(r[0]);
    t.tm_min = Decimal(r[1]);
    t.tm_hour = Decimal(r[2]);
    t.tm_mday = Decimal(r[3]);
    t.tm_mon = Decimal(r[5]) - 1;
    t.tm_year = Decimal(r[6]) + 100;
    t.tm_isdst = -1;
    auto time = mktime(&t);
    // The weekday register is user-defined. Calendar normalization must not
    // repair a corrupt hour, month or impossible day.
    auto expected = EncodeClock(t);
    expected[4] = r[4];
    return ClockValid(time) && expected == r ? time : 0;
}
}  // namespace caibao::alarm

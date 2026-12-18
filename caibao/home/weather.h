#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace caibao {
struct Forecast {
    struct Day {
        int low, high, code;
        std::string date;
    };
    std::string city, updated;
    int temperature, code;
    Day days[2];
};

using Download = std::string (*)(const std::string& url);
constexpr size_t kWeatherLimit = 8192;
bool ValidCity(const std::string& city);
std::optional<Forecast> FetchForecast(const std::string& city, Download download);
const char* Conditions(int code);
std::string Summary(const Forecast& data, int day);

// A single owner schedules requests and applies replies. A failed city change
// must never relabel a previous city's cached forecast.
struct Weather {
    std::string city;
    std::optional<Forecast> data;
    int64_t next = 0;
    bool busy = false;
    bool failed = false;

    bool Select(const std::string& name) {
        if (busy || !ValidCity(name))
            return false;
        if (name != city) {
            *this = Weather{};
            city = name;
        }
        return true;
    }
    bool Begin(int64_t now) {
        if (busy || city.empty() || now < next)
            return false;
        busy = true;
        return true;
    }
    void Finish(int64_t now, std::optional<Forecast> reply) {
        busy = false;
        failed = !reply;
        if (reply)
            data = std::move(reply);
        next = now + (failed ? 300 : 1800);
    }
    std::string Report(int day) const;
};
}  // namespace caibao

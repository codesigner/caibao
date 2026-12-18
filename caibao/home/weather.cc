#include "home/weather.h"

#include <cJSON.h>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <memory>

namespace caibao {
namespace {
using Json = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
Json Parse(const std::string& body) {
    return {
        body.size() > kWeatherLimit ? nullptr : cJSON_ParseWithOpts(body.c_str(), nullptr, true),
        cJSON_Delete};
}
const cJSON* Field(const cJSON* item, const char* key) {
    return cJSON_GetObjectItemCaseSensitive(item, key);
}
std::string Text(const cJSON* item) {
    return cJSON_IsString(item) && item->valuestring ? item->valuestring : "";
}
bool Number(const cJSON* item, double limit) {
    return cJSON_IsNumber(item) && std::abs(item->valuedouble) <= limit;
}
bool Code(const cJSON* item) {
    return Number(item, 99) && item->valueint >= 0 && item->valuedouble == item->valueint;
}
std::string Encode(const std::string& city) {
    std::string out;
    constexpr char hex[] = "0123456789ABCDEF";
    for (unsigned char ch : city) {
        out += '%';
        out += hex[ch >> 4];
        out += hex[ch & 15];
    }
    return out;
}
bool ValidTime(const std::string& value, const char* format, std::tm& parsed) {
    parsed = {};
    parsed.tm_isdst = -1;
    if (!strptime(value.c_str(), format, &parsed))
        return false;
    // Round-trip calendar fields to reject invalid dates and trailing data.
    if (std::mktime(&parsed) == -1)
        return false;
    char buf[32];
    return std::strftime(buf, sizeof(buf), format, &parsed) && value == buf;
}
}  // namespace

bool ValidCity(const std::string& name) {
    return !name.empty() && name.size() <= 64 && name.find_first_not_of(' ') != std::string::npos &&
           name.find_first_of("\r\n\t") == std::string::npos &&
           name.find('\0') == std::string::npos;
}

std::optional<Forecast> FetchForecast(const std::string& city, Download download) {
    if (!ValidCity(city))
        return {};
    Forecast out{};
    char url[320];
    {
        auto json =
            Parse(download("https://geocoding-api.open-meteo.com/v1/search?name=" + Encode(city) +
                           "&count=1&language=zh&format=json"));
        auto place = cJSON_GetArrayItem(Field(json.get(), "results"), 0);
        auto lat = Field(place, "latitude"), lon = Field(place, "longitude");
        out.city = Text(Field(place, "name"));
        if (!ValidCity(out.city) || !Number(lat, 90) || !Number(lon, 180))
            return {};
        snprintf(url, sizeof(url),
                 "https://api.open-meteo.com/v1/forecast?latitude=%.5f&longitude=%.5f"
                 "&daily=weather_code,temperature_2m_max,temperature_2m_min&current=temperature_2m,"
                 "weather_code&timezone=auto&forecast_days=2",
                 lat->valuedouble, lon->valuedouble);
    }
    auto json = Parse(download(url));
    auto current = Field(json.get(), "current"), daily = Field(json.get(), "daily");
    auto temp = Field(current, "temperature_2m"), code = Field(current, "weather_code");
    out.updated = Text(Field(current, "time"));
    std::tm stamp{};
    if (!Number(temp, 100) || !Code(code) || !ValidTime(out.updated, "%Y-%m-%dT%H:%M", stamp))
        return {};
    out.temperature = std::lround(temp->valuedouble);
    out.code = code->valueint;
    for (int i = 0; i < 2; i++) {
        auto at = [&](const char* key) { return cJSON_GetArrayItem(Field(daily, key), i); };
        auto low = at("temperature_2m_min"), high = at("temperature_2m_max"),
             weather = at("weather_code");
        auto date = Text(at("time"));
        if (!ValidTime(date, "%Y-%m-%d", stamp) || !Number(low, 100) || !Number(high, 100) ||
            low->valuedouble > high->valuedouble || !Code(weather))
            return {};
        out.days[i] = {static_cast<int>(std::lround(low->valuedouble)),
                       static_cast<int>(std::lround(high->valuedouble)), weather->valueint, date};
    }
    if (out.days[0].date != out.updated.substr(0, 10))
        return {};
    --stamp.tm_mday;
    if (std::mktime(&stamp) == -1)
        return {};
    char yesterday[16];
    if (!strftime(yesterday, sizeof(yesterday), "%Y-%m-%d", &stamp) ||
        out.days[0].date != yesterday)
        return {};
    return out;
}

const char* Conditions(int code) {
    if (code == 0)
        return "晴";
    if (code == 1 || code == 2)
        return "多云";
    if (code == 3)
        return "阴";
    if (code == 45 || code == 48)
        return "雾";
    if (code >= 51 && code <= 55)
        return "毛毛雨";
    if (code == 56 || code == 57 || code == 66 || code == 67)
        return "冻雨";
    if (code >= 61 && code <= 65)
        return "雨";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86)
        return "雪";
    if (code >= 80 && code <= 82)
        return "阵雨";
    if (code == 95 || code == 96 || code == 99)
        return "雷雨";
    return "未知";
}

std::string Summary(const Forecast& data, int day) {
    const auto& d = data.days[day == 1];
    return std::string(Conditions(d.code)) + "  " + std::to_string(d.low) + " ~ " +
           std::to_string(d.high) + "°C";
}
std::string Weather::Report(int day) const {
    if (city.empty())
        return "尚未设置天气城市";
    if (!data)
        return failed ? "天气暂不可用，稍后自动重试" : "正在查询天气，请稍后查询结果";
    std::string text = failed ? "缓存已过期，更新失败。" : "";
    text += data->city + " " + data->days[day == 1].date + " " + Summary(*data, day);
    if (day == 0)
        text += "，当前 " + std::string(Conditions(data->code)) + " " +
                std::to_string(data->temperature) + "°C";
    return text + "，数据时间 " + data->updated + "，来源 Open-Meteo";
}
}  // namespace caibao

#ifdef NDEBUG
#undef NDEBUG
#endif
#include "home/weather.h"
#include <cassert>

using namespace caibao;
static std::string geo = R"({"results":[{"latitude":31.2,"longitude":121.4,"name":"上海"}]})";
static std::string body =
    R"({"current":{"time":"2026-12-18T13:30","temperature_2m":8.1,"weather_code":51},"daily":{"time":["2026-12-18","2026-12-19"],"temperature_2m_min":[2.3,-1.7],"temperature_2m_max":[9.7,6.2],"weather_code":[61,71]}})";
static std::string DownloadTest(const std::string& url) {
    if (url.find("geocoding-api") != std::string::npos) {
        assert(url.find("%E4%B8%8A%E6%B5%B7") != std::string::npos);
        return geo;
    }
    assert(url.find("latitude=31.20000&longitude=121.40000") != std::string::npos);
    return body;
}
int main() {
    Weather w;
    assert(!w.Begin(0) && !w.Select(" ") && !w.Select(std::string(100, 'x')));
    assert(w.Select("上海") && w.Begin(0));
    assert(!w.Begin(1) && !w.Select("北京"));
    w.Finish(1, FetchForecast("上海", DownloadTest));
    assert(w.data && w.data->temperature == 8 && w.data->days[1].low == -2);
    assert(w.Report(0).find("毛毛雨") != std::string::npos);
    assert(w.Report(1).find("雪") != std::string::npos);
    assert(!w.Begin(1800) && w.Begin(1801));
    w.Finish(1801, {});
    assert(w.data && w.failed && w.Report(0).find("过期") != std::string::npos);
    assert(!w.Begin(2100) && w.Begin(2101));
    w.Finish(2102, FetchForecast("上海", DownloadTest));
    assert(!w.failed && w.Select("北京") && !w.data);
    auto good = body;
    body.replace(body.find("12-19"), 5, "12-20");
    assert(!FetchForecast("上海", DownloadTest));
    body = good;
    body.replace(body.find("13:30"), 5, "25:99");
    assert(!FetchForecast("上海", DownloadTest));
    body = good;
    body.replace(body.find("8.1"), 3, "null");
    assert(!FetchForecast("上海", DownloadTest));
    body = good.substr(0, good.size() - 4);
    assert(!FetchForecast("上海", DownloadTest));
    body = std::string(kWeatherLimit + 1, 'x');
    assert(!FetchForecast("上海", DownloadTest));
    geo = "{}";
    assert(!FetchForecast("上海", DownloadTest));
}

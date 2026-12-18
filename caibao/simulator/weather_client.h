#pragma once
#include <curl/curl.h>
#include <future>
#include "home/weather.h"

namespace caibao {
inline std::string CurlDownload(const std::string& url) {
    std::string body;
    auto* curl = curl_easy_init();
    if (!curl)
        return {};
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(
        curl, CURLOPT_WRITEFUNCTION,
        +[](char* buf, size_t size, size_t count, void* dst) -> size_t {
            auto& text = *static_cast<std::string*>(dst);
            if (size * count > kWeatherLimit - text.size())
                return 0;
            text.append(buf, size * count);
            return size * count;
        });
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    auto result = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    if (result != CURLE_OK)
        return {};
    return body;
}

struct WeatherClient {
    Weather weather;
    std::future<std::optional<Forecast>> task;
    bool Poll(int64_t seconds) {
        if (task.valid() && task.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            weather.Finish(seconds, task.get());
            return true;
        }
        if (weather.Begin(seconds)) {
            task = std::async(std::launch::async, FetchForecast, weather.city, CurlDownload);
        }
        return false;
    }
};
}  // namespace caibao

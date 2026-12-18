#pragma once
#include <atomic>
#include <string_view>
#include "companion/navigation.h"

namespace companion {
inline std::optional<Page> ResolvePage(std::string_view name) {
    if (name == "home" || name == "桌面")
        return Page::Home;
    if (name == "focus" || name == "番茄钟")
        return Page::Focus;
    if (name == "assistant" || name == "助手")
        return Page::Assistant;
    if (name == "hanzi" || name == "汉字学习")
        return Page::Hanzi;
    return std::nullopt;
}

// The voice task submits a single destination. Only the display task may touch LVGL.
struct Destination {
    Page page;
    int word = -1;
};
class PageRequests {
public:
    void Open(Page page, int word = -1) {
        pending_.store(((static_cast<unsigned>(word) + 1) << 8) | (1 + static_cast<unsigned>(page)),
                       std::memory_order_relaxed);
    }
    std::optional<Destination> Take(bool idle) {
        if (!idle || !pending_.load(std::memory_order_relaxed))
            return std::nullopt;
        auto value = pending_.exchange(0, std::memory_order_relaxed);
        return Destination{static_cast<Page>((value & 255) - 1), static_cast<int>(value >> 8) - 1};
    }

private:
    std::atomic<unsigned> pending_{0};
};
}  // namespace companion

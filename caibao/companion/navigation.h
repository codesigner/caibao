#pragma once

#include <cstdint>
#include <optional>

namespace companion {

enum class Page { Home, Focus, Assistant, Hanzi, Music };
enum class Orientation { Upright, Right, Inverted, Left };
enum class Power { Unknown, Usb, Battery };
enum class Swipe { Left, Right };

// The adapter supplies calibrated quarter-turns. Flat or ambiguous samples are nullopt.
// Emit a destination only on a new stable edge, so manual navigation remains in control.
class RotationNavigation {
public:
    std::optional<Page> Update(uint32_t now_ms, Power power, std::optional<Orientation> sample,
                               bool blocked) {
        if (power != Power::Battery || blocked || !sample) {
            baseline_.reset();
            candidate_.reset();
            return std::nullopt;
        }
        if (!baseline_ || sample == baseline_) {
            baseline_ = sample;
            candidate_.reset();
            return std::nullopt;
        }
        if (candidate_ != sample) {
            candidate_ = sample;
            since_ms_ = now_ms;
            return std::nullopt;
        }
        // Unsigned subtraction also handles a wrapping millisecond counter.
        if (now_ms - since_ms_ < 600) {
            return std::nullopt;
        }
        baseline_ = sample;
        candidate_.reset();
        constexpr Page targets[] = {Page::Home, Page::Focus, Page::Hanzi, Page::Music};
        return targets[static_cast<unsigned>(*sample)];
    }

private:
    std::optional<Orientation> baseline_;
    std::optional<Orientation> candidate_;
    uint32_t since_ms_ = 0;
};

// Called only for a recognized, unconsumed horizontal gesture on a primary page.
constexpr Page Adjacent(Page current, Swipe swipe, Page last = Page::Music) {
    const unsigned count = static_cast<unsigned>(last) + 1;
    const unsigned delta = swipe == Swipe::Left ? 1 : count - 1;
    return static_cast<Page>((static_cast<unsigned>(current) + delta) % count);
}

}  // namespace companion

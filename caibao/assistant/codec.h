#pragma once
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include "assistant/face.h"
#include "codecs/box_audio_codec.h"

namespace caibao {
// Only inspect audio when the face needs it. Never copy a buffer or call LVGL on an audio task.
class MeteredCodec final : public BoxAudioCodec {
public:
    using BoxAudioCodec::BoxAudioCodec;
    static unsigned Sample(Voice mode) {
        watch_.store(mode, std::memory_order_relaxed);
        return level_.exchange(0, std::memory_order_relaxed);
    }
    bool InputData(std::vector<int16_t>& data) override {
        bool ok = BoxAudioCodec::InputData(data);
        if (ok && watch_.load(std::memory_order_relaxed) == Voice::Listening)
            Measure(data, input_channels());
        return ok;
    }
    void OutputData(std::vector<int16_t>& data) override {
        if (watch_.load(std::memory_order_relaxed) == Voice::Speaking)
            Measure(data, output_channels());
        BoxAudioCodec::OutputData(data);
    }

private:
    inline static std::atomic<Voice> watch_{Voice::Idle};
    inline static std::atomic<unsigned> level_{0};
    static void Measure(const std::vector<int16_t>& data, int channels) {
        if (channels <= 0)
            return;
        unsigned peak = 0;
        const size_t stride = std::max<size_t>(1, (data.size() / channels + 31) / 32) * channels;
        for (size_t i = 0; i < data.size(); i += stride)
            peak = std::max(peak, static_cast<unsigned>(std::abs(static_cast<int>(data[i]))));
        level_.store(std::min(peak / 480, 15u), std::memory_order_relaxed);
    }
};
}  // namespace caibao

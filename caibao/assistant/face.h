#pragma once
#include <lvgl.h>
#include <cstdint>

namespace caibao {
enum class Voice { Idle, Connecting, Listening, Speaking };

class Face {
public:
    void Build(lv_obj_t* root, const lv_font_t* font);
    // Level is an unsigned amplitude bucket, not raw PCM.
    void Update(Voice mode, uint32_t ms, unsigned level);

private:
    lv_obj_t *eyes[2]{}, *glints[2]{}, *mouth = nullptr, *tongue = nullptr, *caption = nullptr;
    lv_obj_t* bars[5]{};
    int last_eyes = -1, last_mouth = -1, last_bars = -1;
    Voice previous = Voice::Idle;
    bool initial = true;
};
}  // namespace caibao

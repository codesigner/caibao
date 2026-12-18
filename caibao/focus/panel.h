#pragma once
#include <lvgl.h>
#include "focus/timer.h"

namespace caibao {
enum class FocusAction { None, Start, Pause, Resume, Stop };

struct FocusPanel {
    bool options = false;
    bool confirm_stop = false;
    FocusPlan plan;
    // Input uses physical 480x480 coordinates. The view starts below the status bar.
    FocusAction Release(const FocusTimer& timer, int start_x, int start_y, int x, int y);
    void Build(lv_obj_t* root, const lv_font_t* font, const FocusTimer& timer, int64_t now);
    void Refresh(const FocusTimer& timer, int64_t now);
    void CloseOptions() { options = confirm_stop = false; }

private:
    lv_obj_t *arc = nullptr, *remaining = nullptr;
    int previous = -1;
};
}  // namespace caibao

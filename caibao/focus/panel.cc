#include "focus/panel.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace caibao {
using Phase = FocusTimer::Phase;
FocusAction FocusPanel::Release(const FocusTimer& timer, int start_x, int start_y, int x, int y) {
    int dx = x - start_x, dy = y - start_y;
    const bool tap = std::abs(dx) < 16 && std::abs(dy) < 16;
    if (options) {
        if ((dy > 72 && 2 * dy > 3 * std::abs(dx)) ||
            (tap && x >= 55 && x <= 425 && y >= 353 && y <= 443))
            CloseOptions();
        else if (tap && timer.active() && x >= 55 && x <= 425 && y >= 207 && y <= 301) {
            if (confirm_stop) {
                CloseOptions();
                return FocusAction::Stop;
            }
            confirm_stop = true;
        } else if (tap && !timer.active() && x >= 24 && x <= 456 && std::abs(x - 240) > 80) {
            int delta = x < 240 ? -1 : 1;
            if (y >= 106 && y <= 202)
                plan.minutes = std::clamp(plan.minutes + delta, 1, 90);
            if (y >= 221 && y <= 317)
                plan.rounds = std::clamp(plan.rounds + delta, 1, 12);
        }
    } else if (start_y >= 380 && dy <= -72 && -2 * dy > 3 * std::abs(dx)) {
        options = true;
        confirm_stop = false;
    } else if (tap && x >= 103 && x <= 377 && y >= 120 && y <= 374) {
        if (!timer.active())
            return FocusAction::Start;
        return timer.paused() ? FocusAction::Resume : FocusAction::Pause;
    }
    return FocusAction::None;
}

void FocusPanel::Build(lv_obj_t* root, const lv_font_t* font, const FocusTimer& timer,
                       int64_t now) {
    constexpr unsigned mint = 0x92e6bf, coral = 0xffb293, white = 0xf8fcf8, ink = 0x192f32;
    lv_obj_set_style_bg_color(root, lv_color_hex(ink), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    arc = remaining = nullptr;
    previous = -1;
    auto label = [&](const char* text, int y, unsigned color, int x = 0) {
        auto* obj = lv_label_create(root);
        lv_label_set_text(obj, text);
        lv_obj_set_style_text_font(obj, font, 0);
        lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
        lv_obj_align(obj, LV_ALIGN_TOP_MID, x, y - 60);
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
        return obj;
    };
    auto box = [&](int x, int y, int w, int h, unsigned color) {
        auto* obj = lv_obj_create(root);
        lv_obj_remove_style_all(obj);
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_size(obj, w, h);
        lv_obj_set_pos(obj, x, y - 60);
        lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(obj, h / 2, 0);
    };
    char text[64];
    if (options) {
        if (timer.active()) {
            label(confirm_stop ? "确认结束本次专注？" : "计时中，结束后可调整", 132, white);
            box(55, 207, 370, 94, coral);
            label(confirm_stop ? "确认结束" : "结束计时", 231, ink);
        } else {
            for (int row = 0; row < 2; ++row) {
                int y = 106 + 115 * row;
                box(24, y, 432, 96, 0x29484b);
                label("-", y + 25, white, -150);
                label("+", y + 25, white, 150);
                snprintf(text, sizeof(text), row == 0 ? "%d 分钟" : "%d 轮",
                         row == 0 ? plan.minutes : plan.rounds);
                label(text, y + 25, coral);
            }
        }
        box(55, 353, 370, 90, mint);
        label("返回", 375, ink);
        return;
    }
    bool work = timer.phase() == Phase::Work || timer.phase() == Phase::Idle;
    bool done = timer.phase() == Phase::Done;
    const char* title = done                                 ? "本次完成"
                        : work                               ? "专注"
                        : timer.phase() == Phase::ShortBreak ? "短休"
                                                             : "长休";
    const auto accent = work ? coral : mint;
    snprintf(text, sizeof(text), "%s   %d / %d", title, timer.completed() + (work ? 1 : 0),
             timer.phase() == Phase::Idle ? plan.rounds : timer.plan().rounds);
    label(text, 64, white);
    arc = lv_arc_create(root);
    lv_obj_remove_style_all(arc);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(arc, 254, 254);
    lv_obj_set_pos(arc, 113, 60);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_range(arc, 0, 1000);
    for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_arc_width(arc, 12, part);
        lv_obj_set_style_arc_color(arc, lv_color_hex(part == LV_PART_MAIN ? 0x345053 : accent),
                                   part);
        lv_obj_set_style_arc_rounded(arc, true, part);
    }
    remaining = label("", 193, white);
#if LV_FONT_MONTSERRAT_48
    lv_obj_set_style_text_font(remaining, &lv_font_montserrat_48, 0);
#endif
    label(done              ? "再来一次"
          : !timer.active() ? "开始"
          : timer.paused()  ? "继续"
                            : "暂停",
          257, accent);
    label(timer.active() ? "上滑结束计时" : "上滑设置", 384, 0xbdd2cf);
    Refresh(timer, now);
}

void FocusPanel::Refresh(const FocusTimer& timer, int64_t now) {
    if (!remaining)
        return;
    const int seconds =
        timer.phase() == Phase::Idle ? plan.minutes * 60 : (timer.Remaining(now) + 999) / 1000;
    if (previous == seconds)
        return;
    previous = seconds;
    char text[16];
    snprintf(text, sizeof(text), "%02d:%02d", seconds / 60, seconds % 60);
    lv_label_set_text(remaining, text);
    lv_arc_set_value(arc, !timer.active()
                              ? 1000
                              : static_cast<int>(1000LL * timer.Remaining(now) / timer.Duration()));
}
}  // namespace caibao

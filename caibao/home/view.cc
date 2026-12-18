#include "home/view.h"
#include "alarm/book.h"

#include <cstdio>

namespace caibao {
namespace {
constexpr unsigned ink = 0x132c30, mint = 0xa4edd0, white = 0xf7fcf6, amber = 0xffc787;
void Text(lv_obj_t* root, const lv_font_t* font, const std::string& value, int y, unsigned color) {
    auto* text = lv_label_create(root);
    lv_obj_set_style_text_font(text, font, 0);
    lv_obj_set_style_text_color(text, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(text, 424);
    lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(text, font->line_height);
    lv_label_set_text(text, value.c_str());
    lv_obj_align(text, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_add_flag(text, LV_OBJ_FLAG_EVENT_BUBBLE);
}
void Rect(lv_obj_t* root, int x, int y, int w, int h, unsigned color) {
    auto* obj = lv_obj_create(root);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
}
// Rounded segments keep the clock legible without a second large font in flash.
void Digit(lv_obj_t* root, int x, int y, char digit) {
    constexpr int masks[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    constexpr int parts[][4] = {{6, 0, 53, 12},   {53, 6, 12, 48}, {53, 59, 12, 48},
                                {6, 101, 53, 12}, {0, 59, 12, 48}, {0, 6, 12, 48},
                                {6, 51, 53, 12}};
    int mask = digit == '-' ? 0x40 : masks[digit - '0'];
    for (int i = 0; i < 7; i++) {
        const auto& r = parts[i];
        if (mask & (1 << i))
            Rect(root, x + r[0], y + r[1], r[2], r[3], white);
    }
}
}  // namespace

void DrawHome(lv_obj_t* root, const lv_font_t* font, const Weather& weather, std::time_t now,
              bool tomorrow, int64_t next_alarm) {
    std::tm local{};
    char clock[8] = "----";
    char iso[16] = {};
    char date[64] = "等待校时";
    if (localtime_r(&now, &local) && local.tm_year >= 125) {
        constexpr const char* week[] = {"日", "一", "二", "三", "四", "五", "六"};
        strftime(iso, sizeof(iso), "%Y-%m-%d", &local);
        strftime(clock, sizeof(clock), "%H%M", &local);
        snprintf(date, sizeof(date), "%d 月 %d 日   星期%s", local.tm_mon + 1, local.tm_mday,
                 week[local.tm_wday]);
    }
    lv_obj_set_style_bg_color(root, lv_color_hex(ink), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    Text(root, font, date, 7, mint);
    for (int i = 0; i < 4; i++)
        Digit(root, 61 + 86 * i + (i >= 2 ? 35 : 0), 76, clock[i]);
    for (int y : {109, 144})
        Rect(root, 233, y, 14, 14, mint);
    if (next_alarm) {
        Text(root, font, "闹钟  " + alarm::ClockText(next_alarm), 200, amber);
    }
    if (!weather.data) {
        Text(root, font, weather.city.empty() ? "还没有设置天气城市" : weather.city, 253, white);
        Text(root, font,
             weather.city.empty() ? "设置城市后显示天气"
             : weather.failed     ? "暂时无法更新天气"
                                  : "正在查询天气",
             300, mint);
        return;
    }
    const auto& f = *weather.data;
    const auto& d = f.days[tomorrow];
    std::string line = f.city + "   ";
    if (weather.failed || f.days[0].date != iso)
        line += d.date.substr(5);
    else
        line += tomorrow ? "明天" : "今天";
    if (!tomorrow)
        line +=
            "   " + std::string(Conditions(f.code)) + " " + std::to_string(f.temperature) + "°C";
    Text(root, font, line, next_alarm ? 246 : 224, white);
    Text(root, font, Summary(f, tomorrow), next_alarm ? 292 : 277, mint);
    Text(root, &lv_font_montserrat_14,
         "Open-Meteo    /    " + f.updated.substr(5, 5) + "  " + f.updated.substr(11, 5),
         weather.failed ? 375 : 348, 0xbad2cf);
    if (weather.failed)
        Text(root, font, "缓存已过期", next_alarm ? 333 : 317, amber);
}
void DrawRing(lv_obj_t* root, const lv_font_t* font) {
    lv_obj_set_style_bg_color(root, lv_color_hex(ink), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    Text(root, font, "闹钟时间到", 36, white);
    Rect(root, 48, 120, 384, 100, mint);
    Text(root, font, "五分钟后再响", 147, ink);
    Rect(root, 48, 250, 384, 100, amber);
    Text(root, font, "停止响铃", 277, ink);
}
}  // namespace caibao

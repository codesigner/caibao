#include "assistant/face.h"
#include <algorithm>
#include <cstdlib>

namespace caibao {
namespace {
constexpr unsigned dark = 0x132c30, ink = 0x233737, cream = 0xfff3cf, mint = 0x9be9bb;
lv_obj_t* Shape(lv_obj_t* root, int x, int y, int w, int h, unsigned color,
                int radius = LV_RADIUS_CIRCLE) {
    auto* obj = lv_obj_create(root);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    return obj;
}
void Spark(lv_obj_t* root, int x, int y, int n) {
    Shape(root, x - n, y - 2, n * 2, 4, 0xffd990);
    Shape(root, x - 2, y - n, 4, n * 2, 0xffd990);
}
}  // namespace

void Face::Build(lv_obj_t* root, const lv_font_t* font) {
    *this = Face{};
    lv_obj_set_style_bg_color(root, lv_color_hex(dark), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    Spark(root, 60, 101, 9);
    Spark(root, 414, 180, 12);
    Shape(root, 397, 81, 8, 8, mint);
    Shape(root, 48, 208, 7, 7, mint);
    // Sprout and folded leaves around an ivory steamed bun.
    Shape(root, 235, 28, 11, 54, 0x6ec28f);
    Shape(root, 187, 16, 55, 32, 0x73cf91);
    Shape(root, 239, 5, 48, 33, 0xb9ee8c);
    Shape(root, 251, 12, 20, 7, 0xe4ffad);
    Shape(root, 82, 68, 316, 180, 0x4d987b, 89);
    Shape(root, 94, 55, 292, 183, 0xa8e6a4, 91);
    Shape(root, 72, 118, 120, 123, 0x80d8a0);
    Shape(root, 288, 118, 120, 123, 0x80d8a0);
    Shape(root, 101, 83, 278, 164, 0xecc88f, 81);
    Shape(root, 102, 79, 276, 159, cream, 79);
    Shape(root, 142, 60, 196, 120, cream);
    Shape(root, 174, 79, 31, 9, 0xfffdf0);
    Shape(root, 150, 88, 15, 9, 0xfffdf0);
    for (int i = 0; i < 2; i++) {
        const int x = i ? 301 : 179;
        eyes[i] = Shape(root, x - 15, 122, 30, 43, ink);
        glints[i] = Shape(root, x - 8, 128, 10, 11, 0xffffff);
        Shape(root, i ? 310 : 126, 169, 44, 19, 0xffac9b);
        for (int j = 0; j < 3; j++)
            Shape(root, (i ? 320 : 136) + j * 10, 174, 4, 8, 0xff847f);
    }
    mouth = Shape(root, 221, 165, 38, 19, 0x653f39, 17);
    tongue = Shape(root, 230, 174, 20, 8, 0xff8d81);
    for (int i = 0; i < 5; i++)
        bars[i] = Shape(root, 197 + i * 19, 266, 10, 9, mint);
    caption = lv_label_create(root);
    lv_obj_set_style_text_font(caption, font, 0);
    lv_obj_set_style_text_color(caption, lv_color_hex(0xf1fbef), 0);
    lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, 292);
}
void Face::Update(Voice mode, uint32_t ms, unsigned level) {
    if (initial || mode != previous) {
        const char* text = mode == Voice::Idle        ? "菜包  ·  点我说话"
                           : mode == Voice::Listening ? "我在听"
                           : mode == Voice::Speaking  ? "点我打断"
                                                      : "正在连接";
        lv_label_set_text(caption, text);
        initial = false;
        previous = mode;
        last_bars = -1;
    }
    level = std::min(level, 15u);
    int h = ms % 3900 >= 3550 && ms % 3900 < 3690 ? 5 : mode == Voice::Listening ? 49 : 43;
    if (h != last_eyes) {
        last_eyes = h;
        for (int i = 0; i < 2; i++) {
            lv_obj_set_y(eyes[i], 143 - h / 2);
            lv_obj_set_height(eyes[i], h);
            if (h < 10)
                lv_obj_add_flag(glints[i], LV_OBJ_FLAG_HIDDEN);
            else
                lv_obj_remove_flag(glints[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    int opening = mode == Voice::Speaking ? 10 + level * 2 : mode == Voice::Listening ? 11 : 19;
    if (opening != last_mouth) {
        last_mouth = opening;
        lv_obj_set_height(mouth, opening);
        lv_obj_set_y(tongue, 165 + opening - 11);
        if (opening < 16)
            lv_obj_add_flag(tongue, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_remove_flag(tongue, LV_OBJ_FLAG_HIDDEN);
    }
    int pattern =
        mode == Voice::Connecting ? static_cast<int>((ms / 160) % 5) : static_cast<int>(level);
    if (pattern != last_bars) {
        last_bars = pattern;
        for (int i = 0; i < 5; i++) {
            int height = mode == Voice::Connecting ? (i == pattern ? 24 : 7)
                                                   : 7 + pattern * (3 - std::abs(i - 2)) / 2;
            lv_obj_set_height(bars[i], height);
            lv_obj_set_y(bars[i], 270 - height / 2);
        }
    }
}
}  // namespace caibao

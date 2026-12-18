#include "hanzi/panel.h"
#include <cstdlib>

namespace caibao::hanzi {
namespace {
constexpr int left = 116, top = 120, width = 248;
bool inside(int x, int y) { return x >= left && x < left + width && y >= top && y < top + width; }
}  // namespace
void Panel::Build(lv_obj_t* root, const lv_font_t* font, uint32_t now) {
    lv_obj_set_style_bg_color(root, lv_color_hex(0x192f32), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    auto label = [&](int y, unsigned color) {
        auto* o = lv_label_create(root);
        lv_obj_set_style_text_font(o, font, 0);
        lv_obj_set_style_text_color(o, lv_color_hex(color), 0);
        lv_obj_align(o, LV_ALIGN_TOP_MID, 0, y);
        return o;
    };
    header = label(9, 0xfff5de);
    controls = label(326, 0xffd780);
    grid = lv_obj_create(root);
    lv_obj_remove_style_all(grid);
    lv_obj_remove_flag(grid, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(grid, width, width);
    lv_obj_set_pos(grid, left, top - 60);
    lv_obj_set_style_radius(grid, 16, 0);
    lv_obj_set_style_bg_color(grid, lv_color_hex(0xfff5de), 0);
    lv_obj_set_style_bg_opa(grid, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(
        grid,
        [](lv_event_t* e) {
            static_cast<Panel*>(lv_event_get_user_data(e))->Draw(lv_event_get_layer(e));
        },
        LV_EVENT_DRAW_MAIN, this);
    lesson.last = now;
    Refresh();
}
void Panel::Refresh() {
    auto& e = lesson.entry();
    lv_label_set_text_fmt(header, "%s   %s    部首 %s    %s", e.word, e.reading, e.radical,
                          e.example);
    constexpr const char* speeds[] = {"慢速", "常速", "快速"};
    if (lesson.tracing)
        lv_label_set_text(
            controls, used >= std::size(ink) ? "写满了    清空    返回" : "描红中    清空    返回");
    else
        lv_label_set_text_fmt(controls, "%s   %s %u/%u   描红", speeds[lesson.speed],
                              lesson.shown == lesson.count() ? "重播"
                              : lesson.paused                ? "继续"
                                                             : "暂停",
                              lesson.shown, lesson.count());
    lv_obj_invalidate(grid);
}
void Panel::Draw(lv_layer_t* layer) {
    lv_area_t a;
    lv_obj_get_coords(grid, &a);
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.round_start = d.round_end = 1;
    auto line = [&](int x, int y, int u, int v, int w, unsigned color) {
        d.p1.x = a.x1 + x;
        d.p1.y = a.y1 + y;
        d.p2.x = a.x1 + u;
        d.p2.y = a.y1 + v;
        d.width = w;
        d.color = lv_color_hex(color);
        lv_draw_line(layer, &d);
    };
    line(124, 3, 124, 244, 1, 0xe3ceb4);
    line(3, 124, 244, 124, 1, 0xe3ceb4);
    // Draw the guide first so future strokes never cover the highlighted stroke.
    for (int pass = 0; pass < (lesson.tracing ? 1 : 2); ++pass) {
        unsigned n = 1;
        auto coord = [](char c) { return 25 + (c - '0') * 22; };
        for (auto p = lesson.entry().path; *p;) {
            if (*p == ' ') {
                ++n;
                ++p;
                continue;
            }
            if (p[2] && p[2] != ' ' && (pass == 0 || n <= lesson.shown)) {
                unsigned color = pass == 0 ? 0xd7c8b1 : n == lesson.shown ? 0xe86348 : 0x193e40;
                line(coord(p[0]), coord(p[1]), coord(p[2]), coord(p[3]), 11, color);
            }
            p += 2;
        }
    }
    for (unsigned i = 0; i < used; ++i) {
        auto p = ink[i];
        if (p.x == 255)
            continue;
        auto q = i && ink[i - 1].x != 255 ? ink[i - 1] : Point{static_cast<uint8_t>(p.x + 1), p.y};
        line(q.x, q.y, p.x, p.y, 8, 0x238975);
    }
}
void Panel::Update(uint32_t now) {
    if (lesson.Advance(now))
        Refresh();
}
void Panel::Select(unsigned index, uint32_t now) {
    lesson.Start(index, now);
    drawing = false;
    used = 0;
}
bool Panel::Down(int x, int y) {
    drawing = lesson.tracing && inside(x, y);
    if (drawing)
        Move(x, y);
    return drawing;
}
void Panel::Move(int x, int y) {
    if (!drawing || used >= std::size(ink))
        return;
    if (!inside(x, y)) {
        if (used && ink[used - 1].x != 255)
            ink[used++] = {255, 0};
        return;
    }
    x -= left;
    y -= top;
    if (used && ink[used - 1].x != 255 &&
        std::abs(ink[used - 1].x - x) + std::abs(ink[used - 1].y - y) < 5)
        return;
    ink[used++] = {static_cast<uint8_t>(x), static_cast<uint8_t>(y)};
    if (used == std::size(ink))
        Refresh();
    else
        lv_obj_invalidate(grid);
}
bool Panel::Release(int x, int y, int dx, int dy, uint32_t now) {
    if (drawing) {
        Move(x, y);
        if (used < std::size(ink))
            ink[used++] = {255, 0};
        drawing = false;
        if (used == std::size(ink))
            Refresh();
        return true;
    }
    if (std::abs(dy) >= 72 && std::abs(dy) > std::abs(dx)) {
        Select(lesson.index + (dy < 0 ? 1 : std::size(words) - 1), now);
    } else if (std::abs(dx) < 16 && std::abs(dy) < 16) {
        if (y >= 370 && x >= 305) {
            lesson.tracing = !lesson.tracing;
            used = 0;
        } else if (lesson.tracing) {
            if (y >= 370 && x >= 160)
                used = 0;
        } else if (y >= 370 && x < 160)
            lesson.speed = (lesson.speed + 1) % 3;
        else if (lesson.shown == lesson.count())
            lesson.Start(lesson.index, now);
        else
            lesson.paused = !lesson.paused;
    } else
        return false;
    lesson.last = now;
    Refresh();
    return true;
}
}  // namespace caibao::hanzi

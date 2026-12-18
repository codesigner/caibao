#include <SDL.h>
#include <lvgl.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "alarm/book.h"
#include "companion/navigation.h"
#include "focus/timer.h"
#include "home/view.h"
#include "weather_client.h"

using namespace companion;
namespace {
constexpr int size = 480;
std::array<uint32_t, size * size> pixels;
SDL_Window* window;
lv_font_t* chinese;
Page page = Page::Home;
Power power = Power::Usb;
Orientation orientation = Orientation::Upright;
RotationNavigation rotation;
bool dirty = true;
bool dragging = false;
int start_x, start_y;
caibao::alarm::Book alarms;
uint8_t ringing = 0;
time_t alarm_offset = 0;
time_t wallTime() { return time(nullptr) + alarm_offset; }
caibao::WeatherClient client;
bool tomorrow = false;
time_t home_minute = -1;
caibao::FocusTimer focus;
caibao::FocusPlan plan;
int64_t clock_ms = 0;
int64_t skip_ms = 0;
bool options = false;
bool confirm_stop = false;
Page pressed_page = Page::Home;
using Phase = caibao::FocusTimer::Phase;

int secondsLeft() {
    return focus.phase() == Phase::Idle ? plan.minutes * 60
                                        : (focus.Remaining(clock_ms) + 999) / 1000;
}

void toggleFocus() {
    if (!focus.active())
        focus.Start(clock_ms, plan);
    else if (focus.paused())
        focus.Resume(clock_ms);
    else
        focus.Pause(clock_ms);
    dirty = true;
}

void flush(lv_display_t* display, const lv_area_t*, uint8_t* buffer) {
    auto* surface = SDL_GetWindowSurface(window);
    if (!surface ||
        SDL_ConvertPixels(size, size, SDL_PIXELFORMAT_XRGB8888, buffer, size * 4,
                          surface->format->format, surface->pixels, surface->pitch) != 0 ||
        SDL_UpdateWindowSurface(window) != 0) {
        std::fprintf(stderr, "%s\n", SDL_GetError());
        std::exit(1);
    }
    lv_display_flush_ready(display);
}

void box(int x, int y, int w, int h, int radius, unsigned color) {
    auto* obj = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
}

void label(const char* text, int y, const lv_font_t* font, unsigned color, int offset = 0) {
    auto* obj = lv_label_create(lv_screen_active());
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, offset, y);
}

void renderFocus() {
    constexpr unsigned mint = 0x92e6bf, coral = 0xffb293, white = 0xf8fcf8;
    const bool work = focus.phase() == Phase::Work || focus.phase() == Phase::Idle;
    const unsigned accent = work ? coral : mint;
    const bool done = focus.phase() == Phase::Done;
    char text[96];
    if (options) {
        label("番茄钟设置", 34, chinese, white);
        if (focus.active()) {
            label(confirm_stop ? "确认结束本次专注？" : "计时中，结束后可调整", 132, chinese,
                  white);
            box(55, 207, 370, 94, 45, coral);
            label(confirm_stop ? "确认结束" : "结束计时", 231, chinese, 0x192f32);
        } else {
            for (int row = 0; row < 2; row++) {
                const int y = 106 + row * 115;
                box(24, y, 432, 96, 36, 0x29484b);
                label("−", y + 25, chinese, white, -150);
                label("+", y + 25, chinese, white, 150);
                snprintf(text, sizeof(text), row == 0 ? "%d 分钟" : "%d 轮",
                         row == 0 ? plan.minutes : plan.rounds);
                label(text, y + 25, chinese, accent);
            }
        }
        box(55, 353, 370, 90, 44, mint);
        label("返回", 375, chinese, 0x192f32);
        return;
    }
    const char* title = done                                 ? "本次完成"
                        : work                               ? "专注"
                        : focus.phase() == Phase::ShortBreak ? "短休"
                                                             : "长休";
    int round = focus.completed() + (work ? 1 : 0);
    snprintf(text, sizeof(text), "%s   %d / %d", title, round, plan.rounds);
    label(text, 30, chinese, white);
    auto* arc = lv_arc_create(lv_screen_active());
    lv_obj_remove_style_all(arc);
    lv_obj_set_size(arc, 274, 274);
    lv_obj_set_pos(arc, 103, 96);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_range(arc, 0, 1000);
    lv_arc_set_value(arc,
                     done || !focus.active()
                         ? 1000
                         : static_cast<int>(1000LL * focus.Remaining(clock_ms) / focus.Duration()));
    for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_arc_width(arc, 12, part);
        lv_obj_set_style_arc_color(arc, lv_color_hex(part == LV_PART_MAIN ? 0x345053 : accent),
                                   part);
        lv_obj_set_style_arc_rounded(arc, true, part);
    }
    const int seconds = secondsLeft();
    snprintf(text, sizeof(text), "%02d:%02d", seconds / 60, seconds % 60);
    label(text, 179, &lv_font_montserrat_48, white);
    label(done              ? "再来一次"
          : !focus.active() ? "开始"
          : focus.paused()  ? "继续"
                            : "暂停",
          246, chinese, accent);
    label(focus.active() ? "上滑结束计时" : "上滑设置", 384, chinese, 0xbdd2cf);
}

void render() {
    constexpr unsigned ink = 0x192f32;
    constexpr unsigned accents[] = {0x92e6bf, 0xffb293, 0xbdb1ff, 0xffd780, 0x9edaff};
    constexpr const char* titles[] = {"桌面", "番茄钟", "菜包", "汉字学习", "音乐"};
    constexpr const char* details[] = {"", "", "我在听", "树   木字旁", "森林之声"};
    const auto i = static_cast<unsigned>(page);
    const auto accent = accents[i];
    lv_obj_clean(lv_screen_active());
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(ink), 0);
    if (page == Page::Home || ringing) {
        label(power == Power::Usb ? "CAIBAO    /    USB" : "CAIBAO    /    BATTERY", 22,
              &lv_font_montserrat_20, accents[0]);
        auto* root = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(root);
        lv_obj_set_size(root, 480, 420);
        lv_obj_set_pos(root, 0, 60);
        lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
        if (ringing)
            caibao::DrawRing(root, chinese);
        else
            caibao::DrawHome(root, chinese, client.weather, wallTime(), tomorrow, alarms.Next());
    } else if (page == Page::Focus) {
        renderFocus();
    } else {
        label(power == Power::Usb ? "CAIBAO    /    USB" : "CAIBAO    /    BATTERY", 30,
              &lv_font_montserrat_20, accent);
        label(titles[i], 77, chinese, 0xffffff);
        box(112, 140, 256, 158, 78, accent);
        if (page == Page::Assistant) {
            for (int x : {184, 278})
                box(x, 190, 18, 38, 9, ink);
            for (int x : {155, 291})
                box(x, 232, 34, 12, 6, 0xff9283);
            box(222, 226, 36, 16, 8, ink);
            box(221, 221, 38, 13, 6, accent);
        } else {
            constexpr const char* values[] = {"", "", "", "shù", "01:24"};
            label(values[i], i == 3 ? 197 : 191, i == 3 ? chinese : &lv_font_montserrat_48, ink);
        }
        label(details[i], 330, chinese, 0xffffff);
    }
    if (!options && !ringing)
        for (unsigned j = 0; j < 5; ++j)
            box(167 + 32 * j, 447, i == j ? 22 : 10, 10, 5, i == j ? accent : 0x527073);
    lv_refr_now(nullptr);
    dirty = false;
}

void update(int64_t now) {
    if (client.Poll(now / 1000))
        dirty = true;
    const auto minute = wallTime() / 60;
    if (alarms.Next() && wallTime() >= alarms.Next()) {
        ringing |= alarms.Advance(wallTime());
        dragging = false;
        dirty = true;
    }
    if (page == Page::Home && home_minute != minute) {
        home_minute = minute;
        dirty = true;
    }
    const int previous = secondsLeft();
    clock_ms = now + skip_ms;
    if (focus.Update(clock_ms)) {
        dragging = false;
        options = confirm_stop = false;
        dirty = true;
    }
    if (page == Page::Focus && previous != secondsLeft())
        dirty = true;
    if (auto target = rotation.Update(now, power, orientation, dragging || options || ringing)) {
        page = *target;
        dirty = true;
    }
}

void key(SDL_Keycode code, int64_t now) {
    update(now);
    if (ringing)
        return;
    if (code == SDLK_a && !alarms.Next()) {
        time_t then = wallTime() + 60;
        std::tm date{};
        localtime_r(&then, &date);
        alarms.Set(0, date.tm_hour * 60 + date.tm_min, caibao::alarm::Repeat::Once, wallTime());
        dirty = true;
        return;
    }
    if (code == SDLK_t && alarms.Next()) {
        alarm_offset += alarms.Next() - wallTime();
        update(now);
        return;
    }
    if (code == SDLK_f && focus.active() && !focus.paused()) {
        skip_ms += 60000;
        update(now);
        return;
    }
    if (options)
        return;
    if (code == SDLK_SPACE && page == Page::Focus) {
        toggleFocus();
        return;
    }
    if (code == SDLK_b)
        power = power == Power::Usb ? Power::Battery : Power::Usb;
    else if (code == SDLK_LEFT || code == SDLK_RIGHT)
        page = Adjacent(page, code == SDLK_RIGHT ? Swipe::Left : Swipe::Right);
    else if (code >= SDLK_1 && code <= SDLK_4)
        orientation = static_cast<Orientation>(code - SDLK_1);
    else
        return;
    update(now);
    dirty = true;
}

void down(int x, int y) {
    pressed_page = page;
    start_x = x;
    start_y = y;
    dragging = true;
}
void up(int x, int y) {
    if (!dragging)
        return;
    dragging = false;
    const int dx = x - start_x, dy = y - start_y;
    if (pressed_page != page)
        return;
    bool tap = std::abs(dx) < 16 && std::abs(dy) < 16;
    if (ringing) {
        const bool snooze = y >= 180 && y < 280;
        if (tap && x >= 48 && x < 432 && (snooze || (y >= 310 && y < 410))) {
            alarms.Resolve(ringing, wallTime(), snooze);
            ringing = 0;
            dirty = true;
        }
        return;
    }
    if (page == Page::Home && tap) {
        tomorrow = !tomorrow;
        dirty = true;
        return;
    }
    if (options) {
        if (dy > 72 && std::abs(dy) > std::abs(dx) * 1.5)
            options = false;
        if (tap && x >= 55 && x <= 425 && y >= 353 && y <= 443)
            options = false;
        else if (tap && focus.active() && x >= 55 && x <= 425 && y >= 207 && y <= 301) {
            if (confirm_stop) {
                focus.Stop();
                options = false;
            } else
                confirm_stop = true;
        } else if (tap && !focus.active() && x >= 24 && x <= 456 && std::abs(x - 240) > 80) {
            int delta = x < 240 ? -1 : 1;
            if (y >= 106 && y <= 202)
                plan.minutes = std::clamp(plan.minutes + delta, 1, 90);
            if (y >= 221 && y <= 317)
                plan.rounds = std::clamp(plan.rounds + delta, 1, 12);
            if (focus.phase() == Phase::Done)
                focus.Stop();
        }
        dirty = true;
        return;
    }
    if (page == Page::Focus && start_y >= 380 && dy <= -72 && -dy > 1.5 * std::abs(dx)) {
        options = true;
        confirm_stop = false;
        dirty = true;
        return;
    }
    if (page == Page::Focus && tap && x >= 103 && x <= 377 && y >= 96 && y <= 370)
        toggleFocus();
    if (std::abs(dx) >= 72 && 2 * std::abs(dx) > 3 * std::abs(dy)) {
        page = Adjacent(page, dx < 0 ? Swipe::Left : Swipe::Right);
        dirty = true;
    }
}

bool test() {
    for (int i = 0; i < 5; ++i) {
        if (static_cast<int>(page) != i)
            return false;
        render();
        const auto name = "page-" + std::to_string(i) + ".bmp";
        if (SDL_SaveBMP(SDL_GetWindowSurface(window), name.c_str()) != 0)
            return false;
        down(350, 200);
        up(150, 205);
    }
    down(100, 100);
    up(200, 300);
    key(SDLK_2, 0);
    update(700);
    if (page != Page::Home)
        return false;
    key(SDLK_b, 800);
    key(SDLK_3, 900);
    update(1499);
    if (page != Page::Home)
        return false;
    update(1500);
    if (page != Page::Hanzi)
        return false;
    key(SDLK_LEFT, 1600);
    key(SDLK_LEFT, 1700);
    down(240, 460);
    up(240, 280);
    if (!options)
        return false;
    render();
    if (SDL_SaveBMP(SDL_GetWindowSurface(window), "settings.bmp") != 0)
        return false;
    down(65, 140);
    up(65, 140);
    down(245, 396);
    up(245, 396);
    down(240, 220);
    up(240, 220);
    if (!focus.active() || secondsLeft() != 1440)
        return false;
    key(SDLK_RIGHT, 1800);
    update(61700);
    key(SDLK_LEFT, 61700);
    key(SDLK_SPACE, 61700);
    update(121700);
    if (!focus.paused() || secondsLeft() != 1380)
        return false;
    key(SDLK_SPACE, 121700);
    key(SDLK_f, 121700);
    if (secondsLeft() != 1320)
        return false;
    render();
    if (SDL_SaveBMP(SDL_GetWindowSurface(window), "focus.bmp") != 0)
        return false;
    down(240, 465);
    up(240, 230);
    down(230, 250);
    up(230, 250);
    if (!focus.active() || !confirm_stop)
        return false;
    down(230, 250);
    up(230, 250);
    if (focus.active() || options)
        return false;
    key(SDLK_SPACE, 121700);
    for (int i = 0; i < 24; i++)
        key(SDLK_f, 121700);
    if (focus.phase() != Phase::ShortBreak || secondsLeft() != 300)
        return false;
    render();
    if (SDL_SaveBMP(SDL_GetWindowSurface(window), "break.bmp") != 0)
        return false;
    for (int i = 0; i < 87; i++)
        key(SDLK_f, 121700);
    if (focus.phase() != Phase::Done || secondsLeft() != 0)
        return false;
    key(SDLK_LEFT, 122000);
    key(SDLK_a, 122001);
    if (!alarms.Next() || page != Page::Home)
        return false;
    render();
    if (SDL_SaveBMP(SDL_GetWindowSurface(window), "next-alarm.bmp") != 0)
        return false;
    key(SDLK_t, 122002);
    if (!ringing)
        return false;
    render();
    if (SDL_SaveBMP(SDL_GetWindowSurface(window), "ring.bmp") != 0)
        return false;
    down(350, 200);
    up(100, 200);
    if (!ringing || page != Page::Home)
        return false;
    down(240, 230);
    up(240, 230);
    if (ringing || !alarms.Next())
        return false;
    key(SDLK_t, 122003);
    down(240, 360);
    up(240, 360);
    return !ringing && !alarms.Next();
}
}  // namespace

int main(int argc, char** argv) {
    const bool snapshot = argc == 3 && std::string(argv[1]) == "--snapshot";
    if (argc == 3 && (snapshot || std::string(argv[1]) == "--city")) {
        if (!client.weather.Select(argv[2]) || curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
            return 1;
    } else if (argc != 1 && !(argc == 2 && std::string(argv[1]) == "--test")) {
        std::fprintf(stderr, "Usage: caibao [--city CITY | --snapshot CITY | --test]\n");
        return 1;
    }
    const bool testing = argc == 2 && std::string(argv[1]) == "--test";
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        return std::fprintf(stderr, "%s\n", SDL_GetError()), 1;
    window = SDL_CreateWindow("Caibao | Preview", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              size, size, testing ? SDL_WINDOW_HIDDEN : 0);
    if (!window)
        return std::fprintf(stderr, "%s\n", SDL_GetError()), 1;
    lv_init();
    lv_tick_set_cb(SDL_GetTicks);
    auto* display = lv_display_create(size, size);
    lv_display_set_buffers(display, pixels.data(), nullptr, sizeof(pixels),
                           LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);
    chinese = lv_freetype_font_create(CAIBAO_FONT, LV_FREETYPE_FONT_RENDER_MODE_BITMAP, 30,
                                      LV_FREETYPE_FONT_STYLE_NORMAL);
    if (!chinese)
        return std::fprintf(stderr, "Cannot load %s\n", CAIBAO_FONT), 1;
    bool ok = true;
    if (snapshot) {
        client.Poll(0);
        client.task.wait();
        client.Poll(1);
        render();
        std::printf("%s\n", client.weather.Report(0).c_str());
        ok = client.weather.data.has_value() &&
             SDL_SaveBMP(SDL_GetWindowSurface(window), "home.bmp") == 0;
        down(240, 250);
        up(240, 250);
        render();
        ok = ok && tomorrow && SDL_SaveBMP(SDL_GetWindowSurface(window), "tomorrow.bmp") == 0;
    } else if (testing)
        ok = test();
    else {
        bool running = true;
        while (running) {
            SDL_Event event;
            if (SDL_WaitEventTimeout(&event, 30)) {
                switch (event.type) {
                    case SDL_QUIT:
                        running = false;
                        break;
                    case SDL_KEYDOWN:
                        if (event.key.keysym.sym == SDLK_ESCAPE)
                            running = false;
                        else if (!event.key.repeat)
                            key(event.key.keysym.sym, SDL_GetTicks64());
                        break;
                    case SDL_MOUSEBUTTONDOWN:
                        down(event.button.x, event.button.y);
                        break;
                    case SDL_MOUSEBUTTONUP:
                        update(SDL_GetTicks64());
                        up(event.button.x, event.button.y);
                        break;
                    case SDL_WINDOWEVENT:
                        if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
                            dragging = false;
                        if (event.window.event == SDL_WINDOWEVENT_EXPOSED)
                            dirty = true;
                        break;
                }
            }
            update(SDL_GetTicks64());
            if (dirty)
                render();
        }
    }
    lv_obj_clean(lv_screen_active());
    lv_freetype_font_delete(chinese);
    lv_deinit();
    SDL_DestroyWindow(window);
    SDL_Quit();
    if (client.task.valid())
        client.task.wait();
    if (!client.weather.city.empty())
        curl_global_cleanup();
    return ok ? 0 : 1;
}

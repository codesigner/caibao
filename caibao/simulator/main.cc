#include <SDL.h>
#include <lvgl.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "alarm/book.h"
#include "assistant/face.h"
#include "companion/navigation.h"
#include "focus/panel.h"
#include "hanzi/panel.h"
#include "home/view.h"
#include "weather_client.h"

using namespace companion;
namespace {
constexpr int size = 480;
std::array<uint32_t, size * size> pixels;
SDL_Window* window;
lv_font_t* chinese;
caibao::hanzi::Panel writing;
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
caibao::Face face;
caibao::Voice voice = caibao::Voice::Idle;
void nextVoice() {
    voice = static_cast<caibao::Voice>((static_cast<unsigned>(voice) + 1) % 4);
    dirty = true;
}
void animate(uint32_t now) {
    unsigned level = voice == caibao::Voice::Speaking || voice == caibao::Voice::Listening
                         ? (now / 91 * 7) % 16
                         : 0;
    face.Update(voice, now, level);
}
bool tomorrow = false;
time_t home_minute = -1;
caibao::FocusTimer focus;
caibao::FocusPanel panel;
auto& plan = panel.plan;
int64_t clock_ms = 0;
int64_t skip_ms = 0;
auto& options = panel.options;
auto& confirm_stop = panel.confirm_stop;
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

void render() {
    constexpr unsigned ink = 0x192f32;
    constexpr unsigned accents[] = {0x92e6bf, 0xffb293, 0xbdb1ff, 0xffd780, 0x9edaff};
    const auto i = static_cast<unsigned>(page);
    const auto accent = accents[i];
    lv_obj_clean(lv_screen_active());
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(ink), 0);
    if (page != Page::Music || ringing) {
        label(power == Power::Usb ? "CAIBAO    /    USB" : "CAIBAO    /    BATTERY", 22,
              &lv_font_montserrat_20, accents[0]);
        auto* root = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(root);
        lv_obj_set_size(root, 480, 420);
        lv_obj_set_pos(root, 0, 60);
        lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
        if (ringing)
            caibao::DrawRing(root, chinese);
        else if (page == Page::Hanzi)
            writing.Build(root, chinese, SDL_GetTicks());
        else if (page == Page::Assistant) {
            face.Build(root, chinese);
            animate(1000);
        } else if (page == Page::Focus)
            panel.Build(root, chinese, focus, clock_ms);
        else
            caibao::DrawHome(root, chinese, client.weather, wallTime(), tomorrow, alarms.Next());

    } else {
        label(power == Power::Usb ? "CAIBAO    /    USB" : "CAIBAO    /    BATTERY", 30,
              &lv_font_montserrat_20, accent);
        label("音乐", 77, chinese, 0xffffff);
        box(112, 140, 256, 158, 78, accent);
        label("01:24", 191, &lv_font_montserrat_48, ink);
        label("森林之声", 330, chinese, 0xffffff);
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
    if (code == SDLK_SPACE && page == Page::Assistant) {
        nextVoice();
        return;
    }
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
    if (page == Page::Hanzi && !ringing && !dirty)
        writing.Down(x, y);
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
    if (page == Page::Hanzi && !dirty && writing.Release(x, y, dx, dy, SDL_GetTicks()))
        return;
    if (page == Page::Assistant && tap) {
        nextVoice();
        return;
    }
    if (page == Page::Home && tap) {
        tomorrow = !tomorrow;
        dirty = true;
        return;
    }
    if (page == Page::Focus) {
        const bool was_options = options;
        auto action = panel.Release(focus, start_x, start_y, x, y);
        if (action == caibao::FocusAction::Stop)
            focus.Stop();
        else if (action != caibao::FocusAction::None)
            toggleFocus();
        dirty = true;
        if (was_options || options)
            return;
    }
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
        if (page == Page::Assistant) {
            for (int n = 0; n < 4; n++) {
                nextVoice();
                animate(1370);
                lv_refr_now(nullptr);
                const auto file = "voice-" + std::to_string(n) + ".bmp";
                if (SDL_SaveBMP(SDL_GetWindowSurface(window), file.c_str()) != 0)
                    return false;
            }
        }
        if (page == Page::Hanzi) {
            down(340, 400);
            up(340, 400);
            down(130, 175);
            writing.Move(250, 175);
            up(440, 175);
            if (page != Page::Hanzi || !writing.lesson.tracing)
                return false;
            lv_refr_now(nullptr);
            if (SDL_SaveBMP(SDL_GetWindowSurface(window), "trace.bmp") != 0)
                return false;
            down(340, 400);
            up(340, 400);
            down(245, 300);
            up(245, 150);
            if (writing.lesson.index != 1)
                return false;
            down(245, 150);
            up(245, 300);
            if (writing.lesson.index != 0)
                return false;
            writing.Update(SDL_GetTicks() + 2000);
            lv_refr_now(nullptr);
        }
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
    if (ringing || alarms.Next())
        return false;
    std::array<unsigned, 5> counts{};
    for (unsigned visit = 0; visit < 100; visit++) {
        render();
        const auto i = static_cast<unsigned>(page);
        const auto count = lv_obj_get_child_count(lv_screen_active());
        if (visit >= 5 && counts[i] != count)
            return false;
        counts[i] = count;
        if (page == Page::Focus)
            panel.Refresh(focus, clock_ms);
        down(370, 230);
        up(105, 230);
    }
    return page == Page::Home;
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
                    case SDL_MOUSEMOTION:
                        if (dragging && pressed_page == Page::Hanzi && page == Page::Hanzi &&
                            !dirty && !ringing)
                            writing.Move(event.motion.x, event.motion.y);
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
            else if (page == Page::Hanzi && !ringing) {
                writing.Update(SDL_GetTicks());
                lv_refr_now(nullptr);
            } else if (page == Page::Assistant && !ringing) {
                animate(SDL_GetTicks());
                lv_refr_now(nullptr);
            }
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

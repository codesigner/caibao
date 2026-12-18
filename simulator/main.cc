#include <SDL.h>
#include <lvgl.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "companion/navigation.h"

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

void label(const char* text, int y, const lv_font_t* font, unsigned color) {
    auto* obj = lv_label_create(lv_screen_active());
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, 0, y);
}

// Fixture data only. No microphone, timer or media session is started.
void render() {
    constexpr unsigned ink = 0x192f32;
    constexpr unsigned accents[] = {0x92e6bf, 0xffb293, 0xbdb1ff, 0xffd780, 0x9edaff};
    constexpr const char* titles[] = {"桌面", "番茄钟", "菜包", "汉字学习", "音乐"};
    constexpr const char* details[] = {"晴天   26°C", "专注   第一轮", "我在听", "树   木字旁",
                                       "森林之声"};
    const auto i = static_cast<unsigned>(page);
    const auto accent = accents[i];
    lv_obj_clean(lv_screen_active());
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(ink), 0);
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
        constexpr const char* values[] = {"08:30", "25:00", "", "shù", "01:24"};
        label(values[i], i == 3 ? 197 : 191, i == 3 ? chinese : &lv_font_montserrat_48, ink);
    }
    label(details[i], 330, chinese, 0xffffff);
    for (unsigned j = 0; j < 5; ++j)
        box(167 + 32 * j, 414, i == j ? 22 : 10, 10, 5, i == j ? accent : 0x527073);
    lv_refr_now(nullptr);
    dirty = false;
}

void update(uint32_t now) {
    if (auto target = rotation.Update(now, power, orientation, dragging)) {
        page = *target;
        dirty = true;
    }
}

void key(SDL_Keycode code, uint32_t now) {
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
    start_x = x;
    start_y = y;
    dragging = true;
}
void up(int x, int y) {
    if (!dragging)
        return;
    dragging = false;
    const int dx = x - start_x, dy = y - start_y;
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
    return page == Page::Hanzi;
}
}  // namespace

int main(int argc, char** argv) {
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
    if (testing)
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
                            key(event.key.keysym.sym, SDL_GetTicks());
                        break;
                    case SDL_MOUSEBUTTONDOWN:
                        down(event.button.x, event.button.y);
                        break;
                    case SDL_MOUSEBUTTONUP:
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
            update(SDL_GetTicks());
            if (dirty)
                render();
        }
    }
    lv_obj_clean(lv_screen_active());
    lv_freetype_font_delete(chinese);
    lv_deinit();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}

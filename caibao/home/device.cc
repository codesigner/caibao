#include "home/device.h"
#include <cstdlib>
#include "alarm/device.h"
#include "assistant/codec.h"
#include "companion/pages.h"
#include "focus/device.h"

#include <esp_timer.h>
#include <nvs.h>
#include <atomic>
#include <mutex>
#include "application.h"
#include "board.h"
#include "hanzi/panel.h"
#include "home/view.h"
#include "mcp_server.h"
#include "settings.h"

namespace caibao {
namespace {
Weather weather;
companion::PageRequests requests;
std::atomic<uint32_t> show_until{0};
std::mutex lock;
unsigned revision = 1;
int64_t Seconds() { return esp_timer_get_time() / 1000000; }

std::string DownloadUrl(const std::string& url) {
    auto* net = Board::GetInstance().GetNetwork();
    if (!net)
        return {};
    auto http = net->CreateHttp(0);
    if (!http)
        return {};
    http->SetTimeout(8000);
    if (!http->Open("GET", url))
        return {};
    const auto status = http->GetStatusCode();
    if (!status || *status != 200 || http->GetBodyLength() > kWeatherLimit)
        return {};
    std::string body;
    char buf[512];
    while (true) {
        const auto count = http->Read(buf, sizeof(buf));
        if (!count || *count < 0 || body.size() + *count > kWeatherLimit)
            return {};
        if (!*count)
            return body;
        body.append(buf, *count);
    }
}

void Refresh(void*) {
    {
        std::string city;
        {
            std::lock_guard guard(lock);
            city = weather.city;
        }
        auto reply = FetchForecast(city, DownloadUrl);
        std::lock_guard guard(lock);
        weather.Finish(Seconds(), std::move(reply));
        ++revision;
    }
    vTaskDelete(nullptr);
}

// Called under lock. Only one network task may exist at a time.
void Request() {
    if (!weather.Begin(Seconds()))
        return;
    if (xTaskCreate(Refresh, "cb_weather", 8192, nullptr, 2, nullptr) != pdPASS) {
        weather.Finish(Seconds(), {});
        ++revision;
    }
}

struct Desktop {
    lv_obj_t* root;
    unsigned rendered = 0;
    time_t minute = -1;
    bool tomorrow = false;
    int64_t next_poll = 0;
    uint32_t ring = 0;
    uint32_t pressed_ring = 0;
    uint32_t next_alarm = 0;
    companion::Page page = companion::Page::Home;
    hanzi::Panel writing;
    Face face;
    bool face_visible = false;
    bool live = false;
    uint32_t pressed_at = 0;
    FocusPanel panel;
    FocusSnapshot focus;
    bool pressed = false;
    lv_point_t start{};
    bool rebuild = true;
};

void Tick(lv_timer_t* timer) {
    auto& view = *static_cast<Desktop*>(lv_timer_get_user_data(timer));
    auto token = alarm::RingToken();
    if (!token && view.ring) {
        view.ring = 0;
        view.pressed = false;
        view.rendered = 0;
        view.rebuild = true;
    }
    auto state = Application::GetInstance().GetDeviceState();
    const bool live = state == kDeviceStateListening || state == kDeviceStateSpeaking ||
                      state == kDeviceStateConnecting;
    const bool allowed = Seconds() >= show_until.load() && !token;
    if (auto target = requests.Take(allowed && state == kDeviceStateIdle)) {
        view.page = target->page;
        view.pressed = false;
        view.panel.CloseOptions();
        view.writing.Cancel();
        if (target->word >= 0)
            view.writing.Select(target->word, lv_tick_get());
        if (target->page == companion::Page::Home)
            view.tomorrow = false;
        view.rebuild = true;
    }
    const bool show_face =
        allowed && (live || (state == kDeviceStateIdle && view.page == companion::Page::Assistant));
    if (show_face != view.face_visible || (show_face && live != view.live)) {
        view.pressed = false;
        view.face_visible = show_face;
        view.live = live;
        view.rebuild = true;
        view.panel.CloseOptions();
        lv_obj_set_height(view.root, show_face && live ? 340 : 420);
        lv_obj_align(view.root, LV_ALIGN_TOP_MID, 0, 60);
        lv_timer_set_period(timer, show_face ? 90 : 180);
        if (!show_face)
            MeteredCodec::Sample(Voice::Idle);
    }
    if (show_face) {
        if (view.rebuild) {
            lv_obj_remove_flag(view.root, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clean(view.root);
            view.face.Build(view.root,
                            lv_obj_get_style_text_font(lv_screen_active(), LV_PART_MAIN));
            view.rebuild = false;
        }
        auto mode = state == kDeviceStateListening    ? Voice::Listening
                    : state == kDeviceStateSpeaking   ? Voice::Speaking
                    : state == kDeviceStateConnecting ? Voice::Connecting
                                                      : Voice::Idle;
        view.face.Update(mode, lv_tick_get(), MeteredCodec::Sample(mode));
        return;
    }
    if (token) {
        if (view.ring != token) {
            view.ring = token;
            view.pressed = false;
            view.panel.CloseOptions();
            view.rebuild = true;
            lv_obj_remove_flag(view.root, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clean(view.root);
            DrawRing(view.root, lv_obj_get_style_text_font(lv_screen_active(), LV_PART_MAIN));
        }
        return;
    }
    const auto next_alarm = alarm::NextAlarm();
    if (view.next_alarm != next_alarm) {
        view.next_alarm = next_alarm;
        view.rendered = 0;
    }
    if (Application::GetInstance().GetDeviceState() != kDeviceStateIdle ||
        Seconds() < show_until.load()) {
        view.pressed = false;
        view.panel.CloseOptions();
        view.rebuild = true;
        if (!lv_obj_has_flag(view.root, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(view.root, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    if (lv_obj_has_flag(view.root, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(view.root, LV_OBJ_FLAG_HIDDEN);
        view.rendered = 0;
    }
    if (view.page == companion::Page::Hanzi) {
        if (view.rebuild) {
            lv_obj_clean(view.root);
            view.writing.Build(view.root,
                               lv_obj_get_style_text_font(lv_screen_active(), LV_PART_MAIN),
                               lv_tick_get());
            view.rebuild = false;
        } else
            view.writing.Update(lv_tick_get());
        return;
    }
    if (view.page == companion::Page::Focus) {
        auto state = ReadFocus();
        if (view.focus.revision != state.revision) {
            view.pressed = false;
            view.panel.CloseOptions();
            view.focus = state;
            if (state.timer.active())
                view.panel.plan = state.timer.plan();
            view.rebuild = true;
        }
        const auto now_ms = esp_timer_get_time() / 1000;
        if (view.rebuild) {
            lv_obj_clean(view.root);
            view.panel.Build(view.root,
                             lv_obj_get_style_text_font(lv_screen_active(), LV_PART_MAIN),
                             state.timer, now_ms);
            view.rebuild = false;
        } else
            view.panel.Refresh(state.timer, now_ms);
        return;
    }
    auto now = time(nullptr);
    Weather snapshot;
    {
        std::lock_guard guard(lock);
        if (Seconds() >= view.next_poll) {
            view.next_poll = Seconds() + 30;
            Request();
        }
        if (!view.rebuild && view.minute == now / 60 && view.rendered == revision)
            return;
        view.rebuild = false;
        view.rendered = revision;
        view.minute = now / 60;
        snapshot = weather;
    }
    lv_obj_clean(view.root);
    DrawHome(view.root, lv_obj_get_style_text_font(lv_screen_active(), LV_PART_MAIN), snapshot, now,
             view.tomorrow, view.next_alarm);
}
}  // namespace

void ShowSystemMessage(bool visible) { show_until.store(visible ? Seconds() + 8 : 0); }

void AttachHome() {
    static Desktop view{};
    if (view.root)
        return;
    view.root = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(view.root);
    lv_obj_set_size(view.root, 480, 420);
    lv_obj_align(view.root, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(view.root, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(view.root, LV_OBJ_FLAG_FLOATING);
    lv_obj_remove_flag(view.root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(view.root, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(
        view.root,
        [](lv_event_t* event) {
            const auto code = lv_event_get_code(event);
            if (code != LV_EVENT_PRESSING && code != LV_EVENT_PRESSED &&
                code != LV_EVENT_RELEASED && code != LV_EVENT_PRESS_LOST)
                return;
            if (code == LV_EVENT_PRESS_LOST) {
                view.writing.Cancel();
                view.pressed = false;
                return;
            }
            auto* input = lv_indev_active();
            if (!input)
                return;
            lv_point_t pt;
            lv_indev_get_point(input, &pt);
            const bool writing = !view.ring && !view.face_visible &&
                                 view.page == companion::Page::Hanzi && !view.rebuild;
            if (code == LV_EVENT_PRESSING) {
                if (writing && view.pressed)
                    view.writing.Move(pt.x, pt.y);
                return;
            }
            if (code == LV_EVENT_PRESSED) {
                if (writing)
                    view.writing.Down(pt.x, pt.y);
                view.pressed = true;
                view.pressed_ring = view.ring;
                view.pressed_at = lv_tick_get();
                view.start = pt;
                return;
            }
            if (!view.pressed || view.pressed_ring != view.ring || view.ring != alarm::RingToken())
                return;
            view.pressed = false;
            int dx = pt.x - view.start.x, dy = pt.y - view.start.y;
            bool tap = std::abs(dx) < 16 && std::abs(dy) < 16;
            if (view.ring) {
                if (tap && pt.x >= 48 && pt.x < 432) {
                    if (pt.y >= 180 && pt.y < 280)
                        alarm::Respond(view.ring, true);
                    if (pt.y >= 310 && pt.y < 410)
                        alarm::Respond(view.ring, false);
                }
                return;
            }
            auto& app = Application::GetInstance();
            const auto state = app.GetDeviceState();
            if (state != kDeviceStateIdle) {
                if (tap && view.face_visible && view.live &&
                    (state == kDeviceStateListening || state == kDeviceStateSpeaking))
                    app.ToggleChatState();
                return;
            }
            if (view.live && view.face_visible)
                return;
            if (writing && tap && lv_tick_elaps(view.pressed_at) >= 600 &&
                !view.writing.lesson.tracing) {
                app.ToggleChatState();
                return;
            }
            if (writing && view.writing.Release(pt.x, pt.y, dx, dy, lv_tick_get()))
                return;
            if (tap && !view.panel.options &&
                (view.page == companion::Page::Assistant ||
                 lv_tick_elaps(view.pressed_at) >= 600)) {
                app.ToggleChatState();
                return;
            }
            if (!view.panel.options && std::abs(dx) >= 72 && 2 * std::abs(dx) > 3 * std::abs(dy)) {
                view.page = companion::Adjacent(
                    view.page, dx < 0 ? companion::Swipe::Left : companion::Swipe::Right,
                    companion::Page::Hanzi);
                view.rebuild = true;
                return;
            }
            if (view.page == companion::Page::Focus) {
                const auto action =
                    view.panel.Release(view.focus.timer, view.start.x, view.start.y, pt.x, pt.y);
                if (action != FocusAction::None)
                    SubmitFocus(action, view.panel.plan, view.focus.revision);
                view.rebuild = true;
            } else if (tap) {
                view.tomorrow = !view.tomorrow;
                view.rebuild = true;
            }
        },
        LV_EVENT_ALL, nullptr);
    lv_timer_create(Tick, 250, &view);
}

void RegisterDesktopTools(McpServer& server) {
    server.AddTool("self.desktop.open",
                   "用户明确要求切换页面时调用。page 可选 home 桌面、focus 番茄钟、assistant "
                   "助手、hanzi 汉字学习。指定汉字请用 self.hanzi.show。仅切页，不启动或停止计时。",
                   PropertyList({Property("page", kPropertyTypeString)}),
                   [](const PropertyList& p) -> ToolResult {
                       auto page = companion::ResolvePage(p["page"].value<std::string>());
                       if (!page)
                           return std::unexpected("设备暂无此页面");
                       requests.Open(*page);
                       return std::string("已安排在对话和响铃结束后切换页面");
                   });
    server.AddTool(
        "self.hanzi.show",
        "教用户写一个汉字。传单个汉字，成功后请读出拼音、部首和例词，结束对话后设备展示笔顺。",
        PropertyList({Property("word", kPropertyTypeString)}),
        [](const PropertyList& p) -> ToolResult {
            auto index = hanzi::Find(p["word"].value<std::string>());
            if (index < 0)
                return std::unexpected("本地字库暂无这个字");
            requests.Open(companion::Page::Hanzi, index);
            auto& word = hanzi::words[index];
            return std::string(word.word) + " " + word.reading + " 部首 " + word.radical +
                   " 例词 " + word.example;
        });
    {
        std::lock_guard guard(lock);
        weather.Select(Settings("caibao").GetString("city"));
    }
    server.AddTool("self.weather.set_city",
                   "仅在用户要求设置或切换天气城市时调用。保存城市名，异步更新，稍后用 "
                   "self.weather.get 查询。",
                   PropertyList({Property("city", kPropertyTypeString)}),
                   [](const PropertyList& p) -> ToolResult {
                       auto city = p["city"].value<std::string>();
                       if (!ValidCity(city))
                           return std::unexpected("城市名无效");
                       {
                           std::lock_guard guard(lock);
                           if (weather.busy)
                               return std::unexpected("天气正在更新，请稍后重试");
                           weather.busy = true;
                       }
                       nvs_handle_t handle;
                       bool saved = false;
                       if (nvs_open("caibao", NVS_READWRITE, &handle) == ESP_OK) {
                           saved = nvs_set_str(handle, "city", city.c_str()) == ESP_OK &&
                                   nvs_commit(handle) == ESP_OK;
                           nvs_close(handle);
                       }
                       std::lock_guard guard(lock);
                       weather.busy = false;
                       if (!saved)
                           return std::unexpected("无法保存天气城市");
                       weather.Select(city);
                       ++revision;
                       Request();
                       return "天气城市已设为" + city;
                   });
    server.AddTool("self.weather.get",
                   "查询已设置城市的天气，day 为 0 今天、1 明天。过期时须告知数据日期。",
                   PropertyList({Property("day", kPropertyTypeInteger, 0, 0, 1)}),
                   [](const PropertyList& p) -> ToolResult {
                       std::lock_guard guard(lock);
                       Request();
                       return weather.Report(p["day"].value<int>());
                   });
}
}  // namespace caibao

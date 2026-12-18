#include "focus/device.h"

#include <esp_timer.h>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include "alarm/device.h"
#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "display.h"
#include "focus/timer.h"
#include "mcp_server.h"
#include "power_save_timer.h"

namespace caibao {
namespace {
FocusTimer timer;
std::mutex snapshot_lock;
FocusSnapshot snapshot;
void Publish() {
    std::lock_guard guard(snapshot_lock);
    snapshot.timer = timer;
    ++snapshot.revision;
}
esp_timer_handle_t alarm_handle = nullptr;
PowerSaveTimer* power_timer = nullptr;
// The power manager reads this on the ESP timer task. All other state belongs to Application.
std::atomic<bool> active{false};

int64_t Now() { return esp_timer_get_time() / 1000; }

std::string Status(int64_t now) {
    using Phase = FocusTimer::Phase;
    if (timer.phase() == Phase::Idle)
        return "没有进行中的番茄钟";
    if (timer.phase() == Phase::Done)
        return "已完成 " + std::to_string(timer.completed()) + " 轮专注";
    const char* name = timer.phase() == Phase::Work         ? "专注"
                       : timer.phase() == Phase::ShortBreak ? "短休"
                                                            : "长休";
    int round = timer.completed() + (timer.phase() == Phase::Work);
    int seconds = (timer.Remaining(now) + 999) / 1000;
    char text[128];
    snprintf(text, sizeof(text), "%s%s %d/%d  %02d:%02d", timer.paused() ? "已暂停 " : "", name,
             round, timer.plan().rounds, seconds / 60, seconds % 60);
    return text;
}

void Notify(const std::string& text, bool sound) {
    if (alarm::RingToken())
        return;
    power_timer->WakeUp();
    if (auto* display = Board::GetInstance().GetDisplay())
        display->ShowNotification(text, 5000);
    auto& app = Application::GetInstance();
    if (sound && app.GetDeviceState() == kDeviceStateIdle)
        app.PlaySound(Lang::Sounds::OGG_POPUP);
}

bool Arm(int64_t now) {
    if (esp_timer_is_active(alarm_handle))
        esp_timer_stop(alarm_handle);
    if (timer.active() && !timer.paused() &&
        esp_timer_start_once(alarm_handle, 1000LL * timer.Remaining(now)) != ESP_OK) {
        timer.Stop();
        Publish();
        active = false;
        Notify("番茄钟启动失败", false);
        return false;
    }
    Publish();
    active = timer.active();
    return true;
}

bool Advance(int64_t now) {
    if (!timer.Update(now))
        return true;
    if (!Arm(now))
        return false;
    Notify(Status(now), true);
    return true;
}
ToolResult Apply(FocusAction action, FocusPlan plan, int64_t now) {
    if (!alarm_handle)
        return std::unexpected("计时器不可用");
    switch (action) {
        case FocusAction::Start:
            if (!timer.Start(now, plan))
                return std::unexpected("已有任务或参数无效");
            break;
        case FocusAction::Pause:
            if (!timer.Pause(now))
                return std::unexpected("当前无法暂停");
            break;
        case FocusAction::Resume:
            if (!timer.Resume(now))
                return std::unexpected("当前无法继续");
            break;
        case FocusAction::Stop:
            if (!timer.active())
                return std::unexpected("没有进行中的番茄钟");
            timer.Stop();
            break;
        default:
            return std::unexpected("未知的番茄钟操作");
    }
    if (!Arm(now))
        return std::unexpected("计时失败");
    Notify(Status(now), false);
    return Status(now);
}
}  // namespace

FocusSnapshot ReadFocus() {
    std::lock_guard guard(snapshot_lock);
    return snapshot;
}

void SubmitFocus(FocusAction action, FocusPlan plan, unsigned expected_revision) {
    Application::GetInstance().Schedule([=] {
        const auto now = Now();
        if (alarm::RingToken() || !Advance(now) || ReadFocus().revision != expected_revision)
            return;
        auto result = Apply(action, plan, now);
        if (!result)
            Notify(result.error(), false);
    });
}

bool FocusActive() { return active.load(); }

void RegisterFocusTools(McpServer& server, PowerSaveTimer& power) {
    power_timer = &power;
    esp_timer_create_args_t args{};
    args.name = "focus";
    args.callback = [](void*) { Application::GetInstance().Schedule([] { Advance(Now()); }); };
    if (esp_timer_create(&args, &alarm_handle) != ESP_OK)
        return;
    server.AddTool("self.focus.start",
                   "开始番茄钟。minutes 是每轮专注分钟数，rounds 是轮数，short_break 和 long_break "
                   "是休息分钟数。已有任务时先询问是否结束。",
                   PropertyList({Property("minutes", kPropertyTypeInteger, 25, 1, 90),
                                 Property("rounds", kPropertyTypeInteger, 4, 1, 12),
                                 Property("short_break", kPropertyTypeInteger, 5, 1, 30),
                                 Property("long_break", kPropertyTypeInteger, 15, 1, 60)}),
                   [](const PropertyList& p) -> ToolResult {
                       const auto now = Now();
                       if (!Advance(now))
                           return std::unexpected("计时器不可用");
                       return Apply(FocusAction::Start,
                                    {p["minutes"].value<int>(), p["rounds"].value<int>(),
                                     p["short_break"].value<int>(), p["long_break"].value<int>()},
                                    now);
                   });
    server.AddTool("self.focus.control",
                   "操作番茄钟。action 取 status 查询、pause 暂停、resume 继续、stop 结束。",
                   PropertyList({Property("action", kPropertyTypeString)}),
                   [](const PropertyList& p) -> ToolResult {
                       const auto now = Now();
                       if (!Advance(now))
                           return std::unexpected("计时器不可用");
                       const auto action = p["action"].value<std::string>();
                       if (action == "status")
                           return Status(now);
                       if (action == "stop")
                           return Apply(FocusAction::Stop, {}, now);
                       if (action == "pause")
                           return Apply(FocusAction::Pause, {}, now);
                       if (action == "resume")
                           return Apply(FocusAction::Resume, {}, now);
                       return std::unexpected("未知的番茄钟操作");
                   });
}
}  // namespace caibao

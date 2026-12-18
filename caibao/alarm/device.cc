#include "alarm/device.h"
#include "alarm/rtc.h"
#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "display.h"
#include "mcp_server.h"
#include "power_save_timer.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <nvs.h>
#include <sys/time.h>
#include <algorithm>
#include <atomic>

namespace caibao::alarm {
namespace {
constexpr char tag[] = "CaibaoAlarm";
Book book;
PowerSaveTimer* power_timer = nullptr;
i2c_master_dev_handle_t rtc = nullptr;
std::atomic<uint32_t> next{0}, ring{0};
std::atomic<bool> queued{false};
uint32_t generation = 0;
uint8_t ringing = 0;
int64_t started = 0, last_sound = 0;
std::atomic<bool> clock_checked{false};

bool ReadRtc(uint8_t reg, uint8_t* data, size_t size) {
    return rtc && i2c_master_transmit_receive(rtc, &reg, 1, data, size, 100) == ESP_OK;
}
void InitRtc(i2c_master_bus_handle_t bus) {
    i2c_device_config_t config{};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = 0x51;
    config.scl_speed_hz = 100000;
    if (i2c_master_probe(bus, 0x51, 100) != ESP_OK ||
        i2c_master_bus_add_device(bus, &config, &rtc) != ESP_OK)
        return;
    uint8_t control = 0;
    // Do not modify a stopped clock or a device configured for 12-hour mode.
    if (!ReadRtc(0, &control, 1) || (control & 0x22)) {
        i2c_master_bus_rm_device(rtc);
        rtc = nullptr;
        return;
    }
    Registers regs{};
    if (!ClockValid(time(nullptr)) && ReadRtc(4, regs.data(), regs.size())) {
        timeval tv{};
        tv.tv_sec = DecodeClock(regs);
        if (tv.tv_sec)
            settimeofday(&tv, nullptr);
    }
}

void SyncRtc(time_t now) {
    Registers regs{};
    if (!rtc || !ReadRtc(4, regs.data(), regs.size()))
        return;
    auto old = DecodeClock(regs);
    if (old >= now - 2 && old <= now + 2)
        return;
    std::tm local{};
    if (!localtime_r(&now, &local))
        return;
    auto encoded = EncodeClock(local);
    std::array<uint8_t, 8> buffer{4};
    std::copy(encoded.begin(), encoded.end(), buffer.begin() + 1);
    if (i2c_master_transmit(rtc, buffer.data(), buffer.size(), 100) != ESP_OK)
        ESP_LOGW(tag, "RTC sync failed");
}

bool Save(const Book& value) {
    nvs_handle_t handle;
    if (!value.Valid() || nvs_open("caibao", NVS_READWRITE, &handle) != ESP_OK)
        return false;
    bool ok = nvs_set_blob(handle, "alarms_v1", &value, sizeof(value)) == ESP_OK &&
              nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    if (!ok)
        ESP_LOGE(tag, "Alarm persistence failed");
    return ok;
}

void Load() {
    nvs_handle_t handle;
    if (nvs_open("caibao", NVS_READONLY, &handle) != ESP_OK)
        return;
    Book stored{};
    size_t size = sizeof(stored);
    if (nvs_get_blob(handle, "alarms_v1", &stored, &size) == ESP_OK && size == sizeof(stored) &&
        stored.Valid()) {
        for (auto& entry : stored.entries)
            if (entry.enabled && !entry.Due())
                entry = {};
        book = stored;
    }
    nvs_close(handle);
    next = book.Next();
}

void Notice(const char* text) {
    power_timer->WakeUp();
    if (auto* display = Board::GetInstance().GetDisplay())
        display->ShowNotification(text, 4000);
}

bool Finish(bool snooze) {
    if (!ringing || (snooze && !ClockValid(time(nullptr))))
        return false;
    auto candidate = book;
    candidate.Resolve(ringing, time(nullptr), snooze);
    if (!Save(candidate) && snooze)
        return false;
    book = candidate;
    next = book.Next();
    ring = 0;
    ringing = 0;
    Notice(snooze ? "五分钟后再响" : "闹钟已停止");
    return true;
}

void Tick() {
    auto now = time(nullptr);
    auto us = esp_timer_get_time();
    auto& app = Application::GetInstance();
    if (!clock_checked && ClockValid(now) && app.GetDeviceState() == kDeviceStateIdle) {
        SyncRtc(now);
        clock_checked = true;
    }
    if (ClockValid(now) && book.Next() && book.Next() <= now) {
        auto slots = book.Advance(now);
        if (!Save(book))
            ESP_LOGW(tag, "Alarm advanced in memory only");
        if (slots) {
            ringing |= slots;
            ring = ++generation;
            started = us;
            last_sound = us - 4000000;
            if (app.GetDeviceState() == kDeviceStateSpeaking)
                app.AbortSpeaking(kAbortReasonNone);
            Notice("闹钟时间到");
        }
        next = book.Next();
        if (!next.load() && !ringing)
            power_timer->WakeUp();
    }
    if (!ringing)
        return;
    if (us - started >= 60000000) {
        Finish(false);
    } else if (us - last_sound >= 4000000) {
        last_sound = us;
        app.PlaySound(Lang::Sounds::OGG_EXCLAMATION);
    }
}

std::string List() {
    std::string result;
    for (const auto& e : book.entries) {
        if (!e.id)
            continue;
        const char* repeat = e.repeat == Repeat::Once    ? "单次"
                             : e.repeat == Repeat::Daily ? "每天"
                                                         : "工作日";
        char line[96];
        snprintf(line, sizeof(line), "#%d %02d:%02d %s %s\n", static_cast<int>(e.id), e.minute / 60,
                 e.minute % 60, repeat,
                 !e.enabled ? "已暂停"
                 : e.Due()  ? ClockText(e.Due()).c_str()
                            : "响铃中");
        result += line;
    }
    return result.empty() ? "没有闹钟" : result;
}
ToolResult Commit(const Book& candidate) {
    if (!Save(candidate))
        return std::unexpected("保存失败，原闹钟未改动");
    book = candidate;
    next = book.Next();
    power_timer->WakeUp();
    return List();
}
}  // namespace

uint32_t NextAlarm() { return next.load(); }
uint32_t RingToken() { return ring.load(); }
void Respond(uint32_t token, bool snooze) {
    Application::GetInstance().Schedule([token, snooze] {
        if (token && ring == token && !Finish(snooze))
            Notice("贪睡设置失败");
    });
}

void Register(McpServer& server, PowerSaveTimer& power, i2c_master_bus_handle_t bus) {
    power_timer = &power;
    InitRtc(bus);
    Load();
    esp_timer_create_args_t args{};
    args.name = "cb_alarm";
    args.callback = [](void*) {
        // Avoid a second main-loop dispatch every second while no alarm is due.
        const auto due = next.load();
        if (!ring.load() && clock_checked.load() && (!due || time(nullptr) < due))
            return;
        if (queued.exchange(true))
            return;
        Application::GetInstance().Schedule([] {
            Tick();
            queued = false;
        });
    };
    esp_timer_handle_t timer = nullptr;
    if (esp_timer_create(&args, &timer) != ESP_OK ||
        esp_timer_start_periodic(timer, 1000000) != ESP_OK) {
        ESP_LOGE(tag, "Alarm timer unavailable");
        next = 0;
        return;
    }
    server.AddTool("self.alarm.set",
                   "按设备当地时间设闹钟。id=0 新建，修改时先查询并指明 id，重复规则 "
                   "once、weekdays 或 daily。tomorrow=true 表示最早明天。时间有歧义先询问。",
                   PropertyList({Property("hour", kPropertyTypeInteger, 0, 23),
                                 Property("minute", kPropertyTypeInteger, 0, 59),
                                 Property("repeat", kPropertyTypeString, std::string("once")),
                                 Property("id", kPropertyTypeInteger, 0, 0, INT32_MAX),
                                 Property("tomorrow", kPropertyTypeBoolean, false)}),
                   [](const PropertyList& p) -> ToolResult {
                       if (ringing)
                           return std::unexpected("请先处理响铃");
                       const auto rule = p["repeat"].value<std::string>();
                       if (rule != "once" && rule != "daily" && rule != "weekdays")
                           return std::unexpected("重复规则无效");
                       auto now = time(nullptr);
                       if (!ClockValid(now))
                           return std::unexpected("设备尚未校时");
                       auto copy = book;
                       if (!copy.Set(p["id"].value<int>(),
                                     p["hour"].value<int>() * 60 + p["minute"].value<int>(),
                                     rule == "once"    ? Repeat::Once
                                     : rule == "daily" ? Repeat::Daily
                                                       : Repeat::Weekdays,
                                     now, p["tomorrow"].value<bool>()))
                           return std::unexpected("编号无效或闹钟已满");
                       return Commit(copy);
                   });
    server.AddTool("self.alarm.manage",
                   "list 查询。delete 删除、pause 暂停、resume 恢复、skip 跳过一次需先查询 "
                   "id，同时间有多个请先让用户选择。dismiss 停止当前响铃，snooze 五分钟后再响。",
                   PropertyList({Property("action", kPropertyTypeString),
                                 Property("id", kPropertyTypeInteger, 0, 0, INT32_MAX)}),
                   [](const PropertyList& p) -> ToolResult {
                       auto action = p["action"].value<std::string>();
                       if (action == "list")
                           return List();
                       if (action == "dismiss" || action == "snooze") {
                           if (!Finish(action == "snooze"))
                               return std::unexpected("没有响铃或操作失败");
                           return List();
                       }
                       if (ringing)
                           return std::unexpected("请先处理响铃");
                       auto copy = book;
                       if (!copy.Modify(p["id"].value<int>(), action, time(nullptr)))
                           return std::unexpected("请核对闹钟编号、操作和校时状态");
                       return Commit(copy);
                   });
}
}  // namespace caibao::alarm

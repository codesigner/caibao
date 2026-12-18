#include <cassert>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include "wake_phrase.h"

#define ESP_LOGE(...)
#define ESP_LOGW(...)
constexpr int ESP_OK = 0, NVS_READWRITE = 1;
using nvs_handle_t = int;
std::string saved, pending, active;
bool fail_save = false;
int nvs_open(const char*, int, int*) { return ESP_OK; }
int nvs_set_str(int, const char*, const char* value) {
    pending = value;
    return ESP_OK;
}
int nvs_commit(int) {
    if (fail_save)
        return -1;
    saved = pending;
    return ESP_OK;
}
void nvs_close(int) {}
struct Settings {
    explicit Settings(const char*) {}
    std::string GetString(const char*) { return saved; }
};
int esp_mn_commands_clear() {
    active.clear();
    return ESP_OK;
}
int esp_mn_commands_add(int id, const char* word) {
    assert(id == 1);
    active = word;
    return active == "bad bad" ? -1 : ESP_OK;
}
const char* esp_mn_commands_update() { return active == "wrong wrong" ? "invalid" : nullptr; }

struct CustomWakeWord {
    struct Command {
        std::string command, text, action;
    };
    std::deque<Command> commands_{{"cai bao", "菜包", "wake"}};
    std::string language_ = "cn";
    std::mutex input_buffer_mutex_;
    std::vector<int> input_buffer_;
    bool running_ = true;
    int multinet_model_data_ = 1;
    CustomWakeWord* multinet_ = this;
    void clean(int) {}
    bool InstallCommands();
    bool SetWakePhrase(const std::string&, const std::string&);
    bool RestoreWakePhrase();
};

#include "wake_settings.cc"

int main() {
    CustomWakeWord device;
    assert(device.RestoreWakePhrase() && active == "cai bao");
    for (auto bad : {"", "cai", "cai bao ", "cai  bao", "Cai Bao", "cai4 bao1", "cai|bao",
                     "bad bad", "wrong wrong"}) {
        assert(!device.SetWakePhrase("菜包", bad));
        assert(saved.empty() && active == "cai bao");
    }
    assert(!device.SetWakePhrase("菜", "cai"));
    assert(
        !device.SetWakePhrase("菜包菜包菜包菜包菜包", "cai bao cai bao cai bao cai bao cai bao"));
    assert(device.SetWakePhrase("小布丁", "xiao bu ding"));
    assert(active == "xiao bu ding" && saved == "小布丁|xiao bu ding");
    CustomWakeWord reboot;
    assert(reboot.RestoreWakePhrase() && active == "xiao bu ding");
    fail_save = true;
    assert(!reboot.SetWakePhrase("菜包", "cai bao"));
    assert(active == "xiao bu ding" && reboot.commands_.front().text == "小布丁");
    fail_save = false;
    assert(reboot.SetWakePhrase("菜包", "cai bao"));
    assert(active == "cai bao" && saved == "菜包|cai bao");
    for (auto bad : {"corrupt", "菜包|", "错词|bad bad"}) {
        saved = bad;
        CustomWakeWord restart;
        assert(restart.RestoreWakePhrase() && active == "cai bao");
    }
}

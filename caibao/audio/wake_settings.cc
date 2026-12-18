#include "settings.h"
#include "wake_phrase.h"
#include "wake_words/custom_wake_word.h"

#include <esp_log.h>
#include <esp_mn_speech_commands.h>
#include <nvs.h>

static constexpr const char* TAG = "CaibaoWake";

bool CustomWakeWord::RestoreWakePhrase() {
    if (!InstallCommands()) {
        ESP_LOGE(TAG, "Cannot install packaged MultiNet commands");
        return false;
    }
    if (language_ == "cn" && commands_.size() == 1 && commands_.front().action == "wake") {
        const auto saved = Settings("wake").GetString("phrase");
        const auto split = saved.find('|');
        if (split != std::string::npos &&
            wake_phrase::Valid(saved.substr(0, split), saved.substr(split + 1))) {
            auto original = commands_.front();
            commands_.front() = {saved.substr(split + 1), saved.substr(0, split), "wake"};
            if (!InstallCommands()) {
                ESP_LOGW(TAG, "Saved wake phrase rejected, restoring packaged default");
                commands_.front() = original;
                if (!InstallCommands()) {
                    return false;
                }
            }
        }
    }
    return true;
}

bool CustomWakeWord::InstallCommands() {
    if (commands_.empty() || esp_mn_commands_clear() != ESP_OK) {
        return false;
    }
    int id = 1;
    for (const auto& command : commands_) {
        if (esp_mn_commands_add(id++, command.command.c_str()) != ESP_OK) {
            return false;
        }
    }
    return esp_mn_commands_update() == nullptr;
}

bool CustomWakeWord::SetWakePhrase(const std::string& text, const std::string& pinyin) {
    if (!wake_phrase::Valid(text, pinyin)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(input_buffer_mutex_);
    if (!multinet_model_data_ || language_ != "cn" || commands_.size() != 1 ||
        commands_.front().action != "wake") {
        return false;
    }
    auto& current = commands_.front();
    if (current.text == text && current.command == pinyin) {
        return true;
    }
    const auto old = current;
    current = {pinyin, text, "wake"};
    input_buffer_.clear();
    multinet_->clean(multinet_model_data_);
    if (InstallCommands()) {
        // Keep label and pronunciation together across power loss.
        nvs_handle_t handle;
        if (nvs_open("wake", NVS_READWRITE, &handle) == ESP_OK) {
            const bool saved =
                nvs_set_str(handle, "phrase", (text + "|" + pinyin).c_str()) == ESP_OK &&
                nvs_commit(handle) == ESP_OK;
            nvs_close(handle);
            if (saved) {
                return true;
            }
        }
    }
    current = old;
    if (!InstallCommands()) {
        ESP_LOGE(TAG, "Cannot restore previous wake phrase");
        running_ = false;
    }
    return false;
}

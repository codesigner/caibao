#pragma once

#include "application.h"
#include "mcp_server.h"

namespace caibao {

inline void RegisterWakeTools(McpServer& mcp_server) {
    mcp_server.AddTool("self.wake_word.get", "查询设备当前的唤醒词。", PropertyList(),
                       [](const PropertyList&) -> ToolResult {
                           const auto words =
                               Application::GetInstance().GetAudioService().GetWakeWords();
                           if (words.size() != 1) {
                               return std::unexpected("唤醒引擎未就绪");
                           }
                           return words.front();
                       });
    mcp_server.AddTool(
        "self.wake_word.set",
        "仅在用户明确要求更换唤醒词时调用。text 为 2 至 8 个汉字，pinyin 为逐字小写无声调拼音，"
        "用单个空格分隔。恢复默认用 菜包 / cai bao。只在工具成功后告知新词。",
        PropertyList(
            {Property("text", kPropertyTypeString), Property("pinyin", kPropertyTypeString)}),
        [](const PropertyList& properties) -> ToolResult {
            const auto text = properties["text"].value<std::string>();
            const auto pinyin = properties["pinyin"].value<std::string>();
            if (!Application::GetInstance().GetAudioService().SetWakePhrase(text, pinyin)) {
                return std::unexpected("未能设置唤醒词，请检查汉字、拼音和设备状态");
            }
            return text;
        });
}

}  // namespace caibao

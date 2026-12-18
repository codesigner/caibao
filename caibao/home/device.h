#pragma once

class McpServer;

namespace caibao {
void RegisterWeatherTools(McpServer& server);
void AttachHome();
void ShowSystemMessage(bool visible);
}  // namespace caibao

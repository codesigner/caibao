#pragma once

class McpServer;

namespace caibao {
void RegisterDesktopTools(McpServer& server);
void AttachHome();
void ShowSystemMessage(bool visible);
}  // namespace caibao

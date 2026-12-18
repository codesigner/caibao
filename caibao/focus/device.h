#pragma once

class McpServer;
class PowerSaveTimer;

namespace caibao {
void RegisterFocusTools(McpServer& server, PowerSaveTimer& power);
bool FocusActive();
}  // namespace caibao

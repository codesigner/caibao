#pragma once
#include "focus/panel.h"

class McpServer;
class PowerSaveTimer;

namespace caibao {
void RegisterFocusTools(McpServer& server, PowerSaveTimer& power);
bool FocusActive();
struct FocusSnapshot {
    FocusTimer timer;
    unsigned revision = 0;
};
FocusSnapshot ReadFocus();
void SubmitFocus(FocusAction action, FocusPlan plan, unsigned expected_revision);
}  // namespace caibao

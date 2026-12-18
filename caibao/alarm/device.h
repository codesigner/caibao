#pragma once
#include <driver/i2c_master.h>
#include <cstdint>
class McpServer;
class PowerSaveTimer;
namespace caibao::alarm {
void Register(McpServer& server, PowerSaveTimer& power, i2c_master_bus_handle_t bus);
uint32_t NextAlarm();
uint32_t RingToken();
void Respond(uint32_t token, bool snooze);
}  // namespace caibao::alarm

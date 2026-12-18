#pragma once

#include <lvgl.h>
#include <ctime>
#include "home/weather.h"

namespace caibao {
// Root is owned by the host. Reserve the top 60 pixels for the board status bar.
void DrawHome(lv_obj_t* root, const lv_font_t* font, const Weather& weather, std::time_t now,
              bool tomorrow);
}  // namespace caibao

#pragma once
#include <lvgl.h>
#include "hanzi/lesson.h"
namespace caibao::hanzi {
class Panel {
public:
    Lesson lesson;
    void Build(lv_obj_t* root, const lv_font_t* font, uint32_t now);
    void Update(uint32_t now);
    void Select(unsigned index, uint32_t now);
    bool Down(int x, int y);
    void Move(int x, int y);
    bool Release(int x, int y, int dx, int dy, uint32_t now);
    void Cancel() { drawing = false; }

private:
    struct Point {
        uint8_t x, y;
    };
    Point ink[512]{};
    unsigned used = 0;
    bool drawing = false;
    lv_obj_t *grid = nullptr, *header = nullptr, *controls = nullptr;
    void Refresh();
    void Draw(lv_layer_t* layer);
};
}  // namespace caibao::hanzi

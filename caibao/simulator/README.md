# 菜包 PC 导航预览

Linux 桌面运行 480 × 480 的 LVGL 窗口。复用板端 `companion/navigation.h` 的翻页与旋转规则。画面是模拟器专用样例，天气、时钟、番茄钟、头像、汉字和播放进度都是静态数据。未连接设备或后端。

## 运行

需要 CMake 3.18+、C++17、SDL2、FreeType 开发包和中文字体。Ubuntu 可安装 `build-essential cmake libsdl2-dev libfreetype-dev fonts-noto-cjk`。从仓库根目录执行。默认复用固件已下载的 LVGL 9.5.0，无须刷机或启动 ESP-IDF。

```sh
cmake -S caibao/simulator -B caibao/simulator/build
cmake --build caibao/simulator/build -j 4
./caibao/simulator/build/caibao
```

全新检出、尚未下载固件组件时，在首次配置前执行以下两行，之后照常构建。也可用 `-Dfont=/绝对路径/字体.ttf` 指定支持中文的系统字体。桌面 FreeType 与设备字库的字形和排版可能略有差异。

```sh
git clone --depth 1 --branch v9.5.0 https://github.com/lvgl/lvgl.git caibao/simulator/build/lvgl-src
cmake -S caibao/simulator -B caibao/simulator/build -DLVGL_DIR="$PWD/caibao/simulator/build/lvgl-src"
```

- 鼠标横拖至少 72 像素，或用左右键循环切页。
- 按 B 切换 USB / 电池。数字键 1～4 模拟正立、右转、倒置、左转。电池模式下换到新方向并保持 600 毫秒，依次对应桌面、番茄钟、汉字和音乐。USB 模式忽略旋转。
- Esc 退出。

## 无显示器测试

`ctest --test-dir caibao/simulator/build --output-on-failure` 使用 SDL dummy 驱动验证横滑循环、斜滑过滤、USB 忽略旋转和电池旋转阈值。五张截图保存在 `caibao/simulator/build/page-0.bmp` 至 `page-4.bmp`。测试直接调用输入处理函数，不覆盖桌面窗口管理器、真实触摸和传感器。

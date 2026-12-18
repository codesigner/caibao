# 菜包 PC 导航预览

Linux 桌面运行 480 × 480 的 LVGL 窗口。复用板端 `companion/navigation.h` 的翻页与旋转规则。番茄钟使用与固件相同的本地计时逻辑。时钟使用电脑时间，指定城市可获取真实天气。头像用合成电平演示，汉字与设备共用本地字库，音乐页仍为示例数据。

## 运行

需要 CMake 3.18+、C++17、SDL2（2.0.18 或更高）、FreeType 开发包和中文字体。Ubuntu 可安装 `build-essential cmake libsdl2-dev libfreetype-dev fonts-noto-cjk libcurl4-openssl-dev libcjson-dev`。从仓库根目录执行。默认复用固件已下载的 LVGL 9.5.0，无须刷机或启动 ESP-IDF。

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

- 运行 `./caibao/simulator/build/caibao --city 上海` 启用[天气](../docs/home.md)。点击桌面切换今天和明天。省略城市时不请求天气服务。
- 鼠标横拖至少 72 像素，或用左右键循环切页。
- 按 B 切换 USB / 电池。数字键 1～4 模拟正立、右转、倒置、左转。电池模式下换到新方向并保持 600 毫秒，依次对应桌面、番茄钟、汉字和音乐。USB 模式忽略旋转。
- 汉字页上下滑换字，点字暂停或继续，结束后点字重播。下方左侧变速，右侧进入描红。描红时在格内按下后拖动，格外左右滑仍可翻页。
- 助手页点头像或按空格，依次预览连接、聆听、说话和待机。模拟器使用合成电平，不会打开麦克风。
- 进入番茄钟后点圆心或按空格开始、暂停或继续。底部上滑设置分钟和轮数，计时中上滑可结束并二次确认。点击返回或向下滑动关闭设置。
- F 让正在运行的番茄钟快进一分钟，便于检查专注与休息切换。切到别的页面仍然计时。Esc 退出。

## 无显示器测试

`ctest --test-dir caibao/simulator/build --output-on-failure` 使用 SDL dummy 驱动验证横滑循环、斜滑过滤、USB 忽略旋转和电池旋转阈值。五张截图保存在 `caibao/simulator/build/page-0.bmp` 至 `page-4.bmp`。同时运行番茄钟逻辑与交互测试，额外保存 focus.bmp、settings.bmp、break.bmp。测试直接调用输入处理函数，不覆盖桌面窗口管理器、真实触摸和传感器。

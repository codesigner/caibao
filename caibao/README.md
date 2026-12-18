# 菜包开发目录

在 [codesigner/caibao](https://github.com/codesigner/caibao) 开发。小智 v2.6.0 是当前基线。产品需求和设计见[方案书](docs/plan.md)，运行与验证见[开发记录](docs/progress.md)。

| 位置 | 内容 |
|---|---|
| [docs/](docs/) | 产品需求、交互、架构、调研和验证记录 |
| [companion/](companion/) | 与硬件无关的导航规则，供设备和模拟器共用 |
| [alarm/](alarm/) | [本地闹钟、日历计算和 RTC](docs/alarm.md) |
| [home/](home/) | [共用桌面、天气服务和城市设置](docs/home.md) |
| [hanzi/](hanzi/) | [离线笔顺、变速和触屏描红](docs/hanzi.md) |
| [assistant/](assistant/) | [菜包头像和语音电平](docs/assistant.md) |
| [focus/](focus/) | 番茄钟状态、设备定时与语音工具，见[操作说明](docs/focus.md) |
| [audio/](audio/) | 唤醒词校验、MultiNet 命令替换、持久化和 MCP 工具 |
| [simulator/](simulator/) | Linux 上的 LVGL + SDL2 预览和无显示器测试 |
| [tests/](tests/) | 菜包主机测试及 ESP-SR、NVS 测试替身 |
| [tools/](tools/) | 合并镜像与分区校验 |

## 与小智的接入边界

新增应用、界面、业务规则和测试优先放在本目录。共用逻辑接收输入、返回结果，设备和模拟器分别提供触控、传感器、网络和时钟。保持上游目录布局，避免复制一份上游文件再修改。

- [根目录构建入口](../build.sh)选定板型、语言和唤醒配置。[构建脚本](../scripts/build.py)处理菜包选项，[资源打包](../scripts/build_default_assets.py)检查所需模型。
- [主组件](../main/CMakeLists.txt)仅在微雪 S3 2.16 选用自定义唤醒时加载 [firmware.cmake](firmware.cmake)。新增的菜包源文件在这里登记。板级入口注册工具，并在专注会话期间拦截闲置自动关机。
- [启动版本检查](../main/application.cc)保留小智激活流程，仅菜包构建跳过自动安装原版固件。
- 通用音频接口负责传递换词请求，识别引擎保留输入锁和命令表的所有权。[换词实现](audio/wake_settings.cc)使用同一把锁完成切换、保存及失败回退。其他板型不加载菜包的 NVS 设置与 MCP 工具。

同步上游时，从仓库根目录执行 `git diff v2.6.0 -- main scripts` 检查接入点，执行 `git diff v2.6.0 -- docs` 检查上游文档是否被改动。升级基线后使用对应版本标签。

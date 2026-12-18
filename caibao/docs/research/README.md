# 调研记录与选型依据

[方案书](../plan.md) · 资料快照为 2026-12-16 至 18 日。区分实物使用反馈、源码检查、发布文件测量和待验证方案。

## 为什么先做一款硬件

ESP32 是芯片系列。经典 ESP32 常见 Xtensa LX6，S2/S3 用 Xtensa LX7，C3/C6 等使用 RISC-V。Xtensa 源自 Tensilica 的可配置处理器架构，和 RISC-V 的机器码不通用；同属 S3 的成品仍可能有不同屏幕、电源、触控、麦克风和引脚。设备是否需要音频链路取决于应用和外设。小智通过编译期选择 Board，把外设差异隔离在板级代码中。板型数随版本变化，不能按芯片名通刷。

本项目以[微雪 2.16](https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.16/)为准。480×480 AMOLED，16 MiB Flash，8 MiB Octal PSRAM，双麦、音频编解码、RTC、QMI8658、AXP2101 和 TF 卡接口。官方带电池版本标示单节 3.7V 1000mAh、MX1.25 2Pin。未核实电芯尺寸，不能由容量推断能否合壳。按[装配说明](https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.16/Instructions-For-Use/)检查极性和绝缘片。

## 固件对比

| 来源 | 可以复用或参考 | 选择理由及边界 |
|---|---|---|
| [小智原版](https://github.com/78/xiaozhi-esp32/tree/4de00aed740595a8713b01f8332b9b2cf30685bc) | main 入口、Application 事件循环、Board、AudioService、Protocol、OTA、MCP | 保持上游协议兼容，跟进修复。单从原版起步需要重做学习与日常应用 |
| [星期八 v1.0.0](https://github.com/happydamon/eighthday-ai-companion/tree/v1.0.0) | MIT，专门适配 2.16。天气、闹钟、计时、汉字、日常提醒、在线音乐均有 MCP，另有灵感盲盒、主题和桌面 | 仅作功能对照。用户已刷入并完成配网。app_ui.cc 约 7298 行，逐页分离。模拟器文档以 Windows MSVC + SDL2 为主，Linux 尚需验证 |
| [AMOLED Media](https://github.com/iceyou2021/Waveshare-ESP32-S3-Touch-AMOLED-2.16-Multimedia-Play) | 本地音频、LRC、封面、TF 卡、文件管理和像素人物 | 多媒体成熟度值得参考，未确认整个项目的复用授权，先独立实现行为 |
| [官方工程](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16) 与 [Brookesia](https://github.com/espressif/esp-brookesia) | 原厂恢复、外设验证、多应用管理和重力球示例 | 用作硬件排障和交互参考，暂不引入第二套桌面框架 |
| [文艺桌面](https://hub.waveshare.net/projects/WS-NHNAD5W5) | 四个朝向切换内容 | 参考交互，需自行验证冲突与防抖 |

星期八使用原小智链路。参考[应用目录](https://github.com/happydamon/eighthday-ai-companion/tree/v1.0.0/main/apps)、[页面路由](https://github.com/happydamon/eighthday-ai-companion/blob/v1.0.0/main/apps/ui_manager/ui_manager.h)、[闹钟工具](https://github.com/happydamon/eighthday-ai-companion/blob/v1.0.0/main/apps/alarm_app/alarm_mcp.cc)、[音乐接入](https://github.com/happydamon/eighthday-ai-companion/blob/v1.0.0/README.md)。UiManager 按需创建并缓存页面，隐藏不保证释放。当前音乐工具接收可播放地址，不负责获得第三方曲库许可。

配网曾出现确认后没有直观反馈，用户随后已连通，根因没有实机日志证明。源码中 [UI 先关弹窗再调度](https://github.com/happydamon/eighthday-ai-companion/blob/v1.0.0/main/apps/app_ui.cc#L3991-L4024)，[状态不允许时仅记日志返回](https://github.com/happydamon/eighthday-ai-companion/blob/v1.0.0/main/boards/common/wifi_board.cc#L174-L228)。正常时用手机连接 Xiaozhi-XXXX，访问 http://192.168.4.1 选择 2.4 GHz。已有网络启动连接超时约 60 秒进入热点。不能据此认定所有失败都由状态机引起。

## 决策 001 · 以小智 v2.6.0 为开发基线

第一次选型偏重交付速度，星期八有现成应用和可运行的整机体验。第二次评估看维护成本、核心改动面、独立可测性、空间和长期同步。选定小智原版发布标签，保留协议、音频、配网、状态机、板级驱动与 MCP，产品层由本项目独立维护。代价是需重新实现计时、学习、天气等应用并搭建主机测试。

| 同路径文件对比 | 星期八相对小智 v2.6.0 增加 / 删除行 |
|---|---:|
| main/application.cc | 430 / 32 |
| main/audio/audio_service.cc | 144 / 60 |
| main/boards/common/wifi_board.cc | 9 / 16 |
| 2.16 板级 .cc | 197 / 89 |
| main/mcp_server.cc | 76 / 6 |

两份发布源码的 scripts/tests 目录 21 个已跟踪文件逐一相同。这批测试不能独立证明星期八新增应用正确。两版本未确认同一分叉点，差异可能包含上游演进。行数不能衡量可靠性，也未复现系统性不稳定。星期八的有界返回栈、惰性建页、语音工具和模拟器仍有参考价值。新应用至少提供一条成功与一条失败路径，改公共层需说明为何板级或应用层无法解决。

[小智 v2.6.0 发布页](https://github.com/78/xiaozhi-esp32/releases/tag/v2.6.0)包含 2.16 专包。提交 `4de00aed740595a8713b01f8332b9b2cf30685bc`，迁移前的 firmware 初始目录树 `7f4ea0996992fbedcadf6cbb904670ed5d1ccca5` 与该提交完全一致。上游更新按发布版本比较差异，单独提交导入变更，重新跑主机和目标板回归。上游自带的 .github 位于 firmware 内，不会自动启用其发布流程。

## 实测镜像

原版 2.16 zip 的 SHA-256 为 `8f4325d982b02d182bca8fdd2035b56c2c46236d780978a0ba724b75f84fbf13`。合并包 11,374,509 B，主程序 2,818,128 B，余 1,310,640 B。资源包 2,985,901 B。相比星期八，同样的布局多出 1,081,984 B 程序余量。编译选项、语言和字体可能不同，不能把差值全归为应用代码。

### 星期八对照

[发布包](https://github.com/happydamon/eighthday-ai-companion/releases/tag/v1.0.0)对应提交 `8a9e622033963f2abccb149ad56119063668e6e9`。合并包 12,795,832 B，SHA-256 为 `a67577e97559acf04dfb0760b3bebd5c2ce830526828d274ef19c522c8015d1b`。按 0x8000 分区表和应用分段解析，校验了应用附加 SHA-256 和资源包校验和。

| 分区 | 分配字节 | 镜像内容 | 剩余字节 |
|---|---:|---:|---:|
| ota_0 | 4,128,768 | 3,900,112 | 228,656 |
| ota_1 | 4,128,768 | 初始无应用 | 保留给升级 |
| assets | 8,388,608 | 4,407,224 | 3,981,384 |

合并镜像含填充，下载体积不能当程序大小。应用数量取决于链接后代码与共享资源，不能按 16 MiB 除以每个独立固件的大小。参见[上游分区表](https://github.com/happydamon/eighthday-ai-companion/blob/v1.0.0/partitions/v2/16m.csv)和[乐鑫文档](https://docs.espressif.com/projects/esp-idf/zh_CN/stable/esp32s3/api-guides/partition-tables.html)。

## 后端与外部限制

- [兼容服务端配置](https://github.com/xinnan-tech/xiaozhi-esp32-server/blob/main/main/xiaozhi-server/config.yaml)包含独立 ASR、LLM、TTS、意图和记忆配置，具备 Gemini 与 OpenAI 兼容适配。豆包、千问、DeepSeek 可走兼容客户端。模型是否能稳定调用工具需要逐项回归。手机豆包所用模型、厂商 API 型号和小智托管模型不能互相推断。
- [小智官方 MCP](https://docs.xiaozhi.me/zh/mcp/)用于扩展技能。硬件购买不保证永久免费或固定额度。语音时长受 ASR、输入输出 token、上下文和 TTS 等计费方式影响。上线前用真实家庭会话统计，记录日上限和耗尽提示。
- [Apple MusicKit](https://developer.apple.com/musickit/)支持 Apple 平台、Android 和网页，未确认可在 ESP32 上完整播放。[网易云硬件接入示例](https://agentic-kit.tuya.com/docs/tutorials/music-play/)涉及设备授权。个人会员无法据此推定可取音频或歌词。打印代理及真实打印机兼容性尚待检验。

## 生态快照

[微雪 84 款 S3 对照表](waveshare-s3-firmware-2026-12-16.csv)保留站内官方、社区、源码及小智 v2.6.0 包链接。按[产品目录](https://docs.waveshare.net/ESP32-S3/)匹配[固件社区](https://hub.waveshare.net/)，74 款有对应入口，60 款列出官方固件、20 款列出社区项目，25 款匹配小智构建及发布包。未匹配不代表不支持，下载次数不等于独立用户。2.16、1.75C、RLCD-4.2 当时分别有 31、13、10 个社区项目。

2.16 可参考的交互还有[掌中粒子](https://hub.waveshare.net/projects/WS-QY7UTAJK)、[重力时钟](https://hub.waveshare.net/projects/WS-RCTMP4TT)、[赛博鱼缸](https://hub.waveshare.net/projects/WS-6QQRKPXD)、[云端生态缸](https://hub.waveshare.net/projects/WS-6AP337A7)、[流光](https://hub.waveshare.net/projects/WS-2PXCQZPX)、[录音终端](https://hub.waveshare.net/projects/WS-YV59FHSD)、[小游戏](https://hub.waveshare.net/projects/WS-GTFHDUAP)、[词光](https://hub.waveshare.net/projects/WS-2FHHEXUY)、[织游桌面](https://hub.waveshare.net/projects/WS-QEMQHHKB)和[屏中水](https://hub.waveshare.net/projects/WS-MVXEUGQM)。仅核过公开资料或下载入口。

其他产品按用途归档。M5Stack Cardputer 的 [Launcher](https://github.com/bmorcelli/Launcher)适合研究独立固件切换；[StackChan](https://github.com/m5stack/StackChan)适合研究角色动作；[乐鑫 BOX-3](https://github.com/espressif/esp-box)和 [ESPHome](https://esphome.io/projects/)可比较语音终端；[LILYGO T-Deck](https://github.com/Xinyuan-LilyGO/T-Deck)侧重 LoRa；[Seeed reTerminal](https://wiki.seeedstudio.com/reterminal_e10xx_main_page/)侧重信息屏。WLED、Tasmota、Meshtastic、MeshCore 分别偏灯光、家居及通信，不作为这台终端的应用基线。

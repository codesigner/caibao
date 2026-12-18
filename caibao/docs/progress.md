# 开发记录

[方案书](plan.md) · [架构与分区](architecture.md) · [镜像与选型证据](research/README.md)

## 当前可试用范围

微雪 S3 2.16 固件支持桌面、番茄钟、助手和汉字四页。音乐仅有模拟器占位页。已编入天气、闹钟、番茄钟、汉字、切页和换唤醒词工具，等待实机与语音服务联调。电池旋转仍只有主机测试。下文按开发顺序保留历次结果。

## 2026-12-18 · M0 进行中，M1 已有主机原型

| 检查 | 结果与边界 |
|---|---|
| 代码基线 | 原版小智 v2.6.0 未改动导入，Git 目录树与上游相同。星期八只在本地保留对照分支 |
| 目标板 | 构建脚本列出 waveshare/esp32-s3-touch-amoled-2.16。不要选择同尺寸的 C6 |
| 上游主机回归 | Linux，Python 3.10，GCC 13，cJSON 和 mbedTLS 开发库。206 个测试通过，无跳过。仅证明上游主机测试通过 |
| 两份镜像 | 已核对 zip 或 bin 的 SHA-256、分区、主程序附加摘要和资源校验和。未刷入 |
| 新导航原型 | [板级导航决策](../companion/navigation.h)通过[主机测试](../tests/navigation_test.cc)。覆盖左右循环、四方向、稳定阈值、锁定、抖动、平放、插拔、未知电源和计数器回绕。未接 LVGL 或真实传感器 |
| PC 预览 | [LVGL + SDL2](../simulator/README.md) 已通过无显示器测试，五页均已渲染。桌面窗口交互、设备 UI 和实际应用功能仍待验证 |
| 可换唤醒词 | [菜包配置](wake-word.md)已接入。主机模拟验证替换、重启恢复和失败回退，尚无实机识别率数据 |
| 尚无证据 | 尚未连接目标板验证屏幕、耗电、音频、自建后端、音乐授权和实体打印 |

第一轮对照测试使用默认环境时缺少 python 命令和部分开发库，C++ 测试也有编译失败。配置 Python 3 别名、GCC 13、cJSON、mbedTLS、OpenSSL 后在原版上完整复测。不能据第一轮失败判定星期八有运行时故障。

## 从项目根目录复核

主机需提供 python3 和指向 Python 3 的 python、支持 C++23 的 c++、pkg-config、OpenSSL、cJSON 和 mbedTLS 开发文件。导航测试独立，仅需 C++17。上游工作流位于 .github/workflows，未验证 fork 的自动构建。

```sh
./caibao/tests/navigation.sh
python3 -B caibao/tests/test_wake.py
(python3 -B -m unittest discover -s scripts/tests -v)
(python3 scripts/build.py --list-boards | grep waveshare/esp32-s3-touch-amoled-2.16)
```

使用 [2.16 官方包](https://github.com/78/xiaozhi-esp32/releases/download/v2.6.0/v2.6.0_waveshare-esp32-s3-touch-amoled-2.16.zip)与[星期八完整镜像](https://github.com/happydamon/eighthday-ai-companion/releases/download/v1.0.0/merged-binary.bin)各运行一次。工具仅检查当前布局及内容完整性，不验证发布者身份，也不写入设备。

```sh
python3 caibao/tools/check_image.py /path/to/v2.6.0_waveshare-esp32-s3-touch-amoled-2.16.zip
python3 caibao/tools/check_image.py /path/to/merged-binary.bin
```

## 菜包构建与下一步

迁移前的提交 `90da330`（对应本仓库 `262d01cb` 的固件代码） 在微雪 ESP32-S3-Touch-AMOLED-2.16 配置下完成编译和合并。使用 `espressif/idf:release-v6.1`，镜像摘要 `sha256:fa1b85b314e104e8b27db06c51ba232fce83146118b7c22858fb71d668d66d39`，ESP-IDF `v6.1.1-990-gf055aa2808c`，ESP-SR 2.4.7。已重新跑通上游 206 个测试、导航测试和 2 项唤醒词测试。

在已激活 ESP-IDF 的终端，从仓库根目录执行。脚本会更新仓库根目录下的本地构建配置。

```sh
idf.py --version
./build.sh
python3 caibao/tools/check_image.py build/merged-binary.bin
```

| 16 MiB 布局 | 本次占用 | 分区剩余 |
|---|---:|---:|
| 单个 OTA 应用槽 | 2,820,544 B | 1,308,224 B |
| 资源 | 5,376,384 B | 3,012,224 B |

合并镜像 SHA-256 为 `e5c5cc8561b014685ebb632736a601a81eb264b29ea7ab1afb7d637e99e26a68`。分区、应用摘要与资源校验和通过。包内含 mn7_cn、fst，中文命令表只有“菜包”（cai bao），阈值 0.2。镜像供本地测试，未刷机。该结果来自菜包构建，不能把与上游发布包的所有大小差异归因于换词功能。

### 公开 fork 迁移验证

[菜包](https://github.com/codesigner/caibao) 以小智 v2.6.0 为共同祖先，保留上游提交历史。固件源码和构建入口都在仓库根目录。迁移后的 `d3f6ecfe` 通过 206 项上游测试、导航和换词主机测试、模拟器无显示器测试及微雪 2.16 编译。合并镜像 SHA-256 为 `66e4528537e4d24c97eb55ce42a9aa6465ef43cb8aa8e866e4c4b792e1ef3980`。镜像校验通过，应用与资源占用和上表一致，尚未刷机。

### 菜包目录拆分

产品文档、调研、导航、换词逻辑、模拟器、测试和工具已归入 [caibao/](../README.md)。上游 docs 目录与 v2.6.0 一致。根目录保留 `./build.sh`。重新验证了 206 项上游测试、导航测试、2 项换词测试和 SDL 无显示器测试。换词测试直接编译拆出的实现，不再按源码行截取函数。

微雪 S3 2.16 编译和镜像校验通过，应用占 2,820,832 B，资源占 5,376,384 B。镜像 SHA-256 为 `343b7fa8fd07bd8ad641e6be810f29fb6aec58164446d7e4c7c4dee13994cee6`。已检查固件包含换词工具和重启恢复代码。未刷机，未构建其他板型。

### 番茄钟首版 · L3 部分实现

[操作与验收](focus.md)涵盖可配置轮次、暂停与继续、长短休及结束。模拟器已接入操作页，设备已接入 MCP、到点通知及闲置关机保护。运行 `ctest --test-dir caibao/simulator/build --output-on-failure` 通过 pages 和 focus 两项测试。导航和换词主机回归通过。微雪 2.16 固件编译及镜像校验通过，应用 2,824,528 B，资源 5,376,384 B。镜像 SHA-256 为 `031c95c8f57d77c4e5a6e8b1d5ec1566c7946ccaa0f7b376a963404760aab7b0`。设备语音、到点唤屏和电池模式未实测，尚缺设备触摸页面及持久化统计。

### 桌面与天气 · D1 部分实现

[桌面使用说明](home.md)记录了城市设置、两天预报和离线行为。模拟器 pages、focus、weather 测试通过。使用上海查询真实服务，已查看今天和次日的实际渲染图。设备已编入桌面和天气 MCP 工具。应用 2,838,384 B，资源 5,376,384 B。镜像 SHA-256 为 `e4aa83252cb95c73cc4be0e2dd767221cef75c0d6c674dc1928e976050d8e51b`，分区与校验通过。尚缺下一闹钟显示，尚未刷机。

### 本地闹钟 · D3 和 D1

[闹钟说明](alarm.md)记录了设备语音接口、桌面下次响铃时间、触屏贪睡和 RTC 恢复策略。模拟器 pages、focus、weather、alarm 四项测试通过。微雪 2.16 固件已编入两个闹钟工具，镜像校验通过。应用 2,847,040 B，资源 5,376,384 B。镜像 SHA-256 为 `753a7104db3ef13eed4f73c0d7b2b98f7ef3d2d2a99110e50cd671fe22023093`。尚未验证实机 RTC、触控、音频抢占、电池续航和 Flash 持久化。

### 设备触屏番茄钟

模拟器和设备复用[番茄钟面板](../focus/panel.cc)。触控动作附带当前计时版本，提交到设备主循环与语音操作顺序执行。面板只在切换页面或状态时重建，普通倒计时只更新数字与进度。模拟器完成 100 次循环切页，各页根节点子对象数稳定。Valgrind 运行 `--test` 未报告错误或丢失内存，退出时仍可达 3,178 B。四项 CTest 通过。应用 2,850,448 B，资源 5,376,384 B，镜像校验通过。尚未刷机验证设备端 LVGL 事件、手感和功耗。

### 助手头像 · A1

[菜包头像](assistant.md)已接入小智状态和编解码器。四项 CTest 通过，模拟器使用合成电平，Valgrind 未报告错误或丢失内存。固件应用 2,852,784 B，镜像校验通过，尚未实机验证。

### 离线汉字学习 · L1

[学习页](hanzi.md)共用 18 个字的字库、逐笔演示和描红。模拟器已验证越界拖动不翻页、换字、暂停、变速和时钟回绕，五项 CTest 通过。Valgrind 未报告错误或丢失内存。应用 2,857,904 B，资源 5,376,384 B，镜像校验通过。待实机验证字库中特殊字符的覆盖、连续描红响应和助手朗读。

### 语音切页 · A3

[语音切页](assistant.md)与指定汉字共用单个待处理目标。已验证四页触屏循环、繁忙时等待、有效目标覆盖和缺失页面拒绝。上游 206 项主机测试通过。应用 2,858,800 B，镜像校验通过，尚未联机验证。

### 启动升级保护

仅菜包预设跳过启动时原版服务器建议或强制的固件升级。目标文件反汇编确认 CheckNewVersion 仍调用 CheckVersion、MarkCurrentVersionValid 和 Activate，不调用 UpgradeFirmware。保留手动升级与资源更新入口。尚未实测服务器拒绝旧版时的行为。

本次应用 2,858,880 B，单槽剩余 1,269,888 B。资源 5,376,384 B，剩余 3,012,224 B。分区、应用摘要及资源校验通过。本地合并镜像 SHA-256 为 `93fb145617686b37803909c90244600ad3738a1127172bb50cc98753830b8e7b`。

### 试机前检查

[离线工具](first-boot.md)已检查本地合并镜像。测试用镜像副本模拟两份完整读回，覆盖损坏的芯片标识、引导程序、分区表、应用、资源，以及同文件、短文件和内容不一致的备份。尚无原机备份或恢复实测。

### 自建服务端 · M2 主机联调

[服务端 2fde0426](https://github.com/codesigner/caibao-server/tree/2fde0426/caibao) 配合固件 15dacbd0，已在 Linux 上通过两组联调测试及 43 项上游工具测试。模拟设备通过 OTA 获取 WebSocket 配置，上传 Opus 测试音。服务端使用本机模拟的转写、流式模型与合成接口，调用由本仓库 FocusTimer 驱动的设备适配器。确认 25 分钟专注状态返回后，下行音频解码成功。另测了重复启动、分页发现、暂停、继续、查询和停止。运行方式见[后端说明](https://github.com/codesigner/caibao-server/blob/main/caibao/README.md)。

本轮未改设备默认 OTA 地址，未连接真实模型或开发板。下一步先验证真实语音质量、打断、重连及超时后的状态查询。

### 下一步

1. 实测[两字唤醒和换词恢复](wake-word.md)，确认短按 BOOT、语音工具发现、掉电保存和误唤醒。刷机前先完成备份并校验恢复路径。
2. 在现有桌面路由接入其余应用，验证 LVGL 横滑、覆盖层、触点归属和真实 VBUS/QMI8658。
3. 对照[交互测试](interaction.md)采集实机结果，核实无卡、满电插线和断网响铃。再用选定的模型服务验证设备工具调用。

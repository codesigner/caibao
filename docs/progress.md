# 开发记录

[方案书](plan.md) · [架构与分区](architecture.md) · [镜像与选型证据](research/README.md)

## 2026-12-18 · M0 进行中，M1 已有主机原型

| 检查 | 结果与边界 |
|---|---|
| 代码基线 | 原版小智 v2.6.0 未改动导入，Git 目录树与上游相同。星期八只在本地保留对照分支 |
| 目标板 | 构建脚本列出 waveshare/esp32-s3-touch-amoled-2.16。不要选择同尺寸的 C6 |
| 上游主机回归 | Linux，Python 3.10，GCC 13，cJSON 和 mbedTLS 开发库。206 个测试通过，无跳过。仅证明上游主机测试通过 |
| 两份镜像 | 已核对 zip 或 bin 的 SHA-256、分区、主程序附加摘要和资源校验和。未刷入 |
| 新导航原型 | [板级导航决策](../firmware/main/boards/waveshare/esp32-s3-touch-amoled-2.16/companion/navigation.h)通过[主机测试](../tests/navigation_test.cc)。覆盖左右循环、四方向、稳定阈值、锁定、抖动、平放、插拔、未知电源和计数器回绕。未接 LVGL 或真实传感器 |
| 尚无证据 | 没有本地已激活的 ESP-IDF 和已连接的目标板。尚未验证目标板构建、屏幕、耗电、音频、自建后端、音乐授权和实体打印 |

第一轮对照测试使用默认环境时缺少 python 命令和部分开发库，C++ 测试也有编译失败。配置 Python 3 别名、GCC 13、cJSON、mbedTLS、OpenSSL 后在原版上完整复测。不能据第一轮失败判定星期八有运行时故障。

## 从项目根目录复核

主机需提供 python3 和指向 Python 3 的 python、支持 C++23 的 c++、pkg-config、OpenSSL、cJSON 和 mbedTLS 开发文件。导航测试独立，仅需 C++17。上游工作流位于子目录，在自己的仓库中需另接 CI。

```sh
./tests/navigation.sh
(cd firmware && python3 -B -m unittest discover -s scripts/tests -v)
(cd firmware && python3 scripts/build.py --list-boards | grep waveshare/esp32-s3-touch-amoled-2.16)
```

使用 [2.16 官方包](https://github.com/78/xiaozhi-esp32/releases/download/v2.6.0/v2.6.0_waveshare-esp32-s3-touch-amoled-2.16.zip)与[星期八完整镜像](https://github.com/happydamon/eighthday-ai-companion/releases/download/v1.0.0/merged-binary.bin)各运行一次。工具仅检查当前布局及内容完整性，不验证发布者身份，也不写入设备。

```sh
python3 tools/check_image.py /path/to/v2.6.0_waveshare-esp32-s3-touch-amoled-2.16.zip
python3 tools/check_image.py /path/to/merged-binary.bin
```

## 下一步

1. 参照[上游工程说明](../firmware/AGENTS.md)固定 ESP-IDF 版本及组件，按[发行工作流](../firmware/.github/workflows/release.yml)使用 espressif/idf:release-v6.1 并记录实际镜像摘要。确认目标配置后在独立构建目录测量原版大小。构建脚本会改本地 sdkconfig 与 build，不能直接覆盖已有目标的配置。
2. 在已激活目标 SDK 的终端执行以下命令。成功后记录 IDF 版本、目标、语言、唤醒词、app 和 assets 大小，并与发布包解释差异。

```sh
cd firmware
idf.py --version
python3 scripts/build.py waveshare/esp32-s3-touch-amoled-2.16 --name esp32-s3-touch-amoled-2.16
```

3. 在 [2.16 板级入口](../firmware/main/boards/waveshare/esp32-s3-touch-amoled-2.16/esp32-s3-touch-amoled-2.16.cc)接入可关闭的页面适配器。用模拟输入验证 LVGL 横滑、覆盖层、触点归属，再读取真实 VBUS/QMI8658。接入前不改板级引脚和通用音频状态机。
4. 备份原设备并校验备份可读，保留本地恢复路径。对照[交互测试](interaction.md)采集实机结果，核实无卡、满电插线和断网响铃。再接单模型和本地工具。

# 菜包 Caibao · 家庭 AI 桌面伙伴

在微雪 ESP32-S3-Touch-AMOLED-2.16 上，用一句话开始学习、听音乐、安排明天，或把今天的练习变成一张纸。闹钟、计时和基本导航留在本地。家庭服务负责对话、内容生成、曲库和打印。

**开发基线为 [小智 v2.6.0](https://github.com/78/xiaozhi-esp32/tree/v2.6.0)**，沿用[上游许可](LICENSE)。星期八仅作功能对照。项目处于基线验证期。下列设计包含尚未实现的能力。当前可运行范围和复现命令见[进度记录](caibao/docs/progress.md)。

默认唤醒词是 **菜包**（`cai bao`）。在 ESP-IDF 环境从仓库根目录执行 `./build.sh` 构建中文版。首次从小智或星期八切换须更新匹配的模型资源。仅下载本仓库不会改变已刷设备。参见[更换唤醒词与验证方法](caibao/docs/wake-word.md)。
菜包版保留小智激活和配置获取，跳过启动时服务端下发的自动固件升级。手动升级仍会替换固件，请确认镜像与板型、分区及唤醒资源匹配。

| 想了解什么 | 从哪里开始 |
|---|---|
| 代码放在哪里，哪些地方接入小智 | [菜包开发目录](caibao/README.md) |
| 产品目标、需求、优先级、版本验收 | [项目方案书](caibao/docs/plan.md) |
| 五个页面如何操作，冲突时谁响应 | [交互规范](caibao/docs/interaction.md) |
| 设备、服务、接口、数据、容量和回滚 | [系统设计](caibao/docs/architecture.md) |
| 为什么选小智原版，哪些结论能复核 | [调研与决策记录](caibao/docs/research/README.md) |
| 离线响铃、工作日和贪睡 | [闹钟使用说明](caibao/docs/alarm.md) |
| 时钟、天气与城市设置 | [桌面使用说明](caibao/docs/home.md) |
| 汉字学习与描红 | [离线字库与语音选字](caibao/docs/hanzi.md) |
| 菜包头像与打断 | [语音状态和触控](caibao/docs/assistant.md) |
| 番茄钟使用和测试 | [本地计时与语音控制](caibao/docs/focus.md) |
| 不刷机预览五页导航 | [Linux PC 模拟器](caibao/simulator/README.md) |
| 首次试机和原机备份核对 | [离线检查与实机验收](caibao/docs/first-boot.md) |
| 自建后端与语音联调 | [caibao-server](https://github.com/codesigner/caibao-server/blob/main/caibao/README.md) |
| 当前进度、启动步骤、下一项工作 | [开发记录](caibao/docs/progress.md) |

每次交付在进度记录补上版本、验证命令、结果和未验证项。修改交互时同步改规范和可复现用例，改变板型、分区或外部依赖时补充决策依据。

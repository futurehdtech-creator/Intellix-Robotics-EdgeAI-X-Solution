
# EdgeAI X1 Plus AI 示例

## 1. 概述

EdgeAI X1 Plus AI 示例由 iOnevision 维护，提供适用于 EdgeAI X1 Plus 开发板的 AI 模型示例、预编译运行程序、视频链路脚本和板端支持文件。

目前主要支持：

- 单路摄像头 AI 推理；
- 双路摄像头 AI 推理；
- 使用开发板摄像头采集实时画面并进行 AI 分析；
- 对存储在开发板上的 MP4 视频文件进行 AI 分析；
- 对网络摄像头或电脑发送的实时视频进行 AI 分析；
- 将呈现 AI 推理结果的视频通过网络实时输出；
- 在开发板上对呈现 AI 推理结果的视频进行分段循环录像；
- 视频链路的启动、停止和状态检查。

这些示例主要用于功能体验、模型验证和应用参考。

运行已有模型示例不需要在电脑上安装模型编译 SDK。模型转换、程序重新编译和二次开发需要使用与 EdgeAI X1 Plus 匹配的开发环境和 SDK。

---

## 2. 仓库中的位置

用户克隆完整仓库后，本目录位于：

```text
<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples
```

例如，完整仓库克隆到板卡目录：

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

则本目录为：

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution/EdgeAI_X1_Plus/ai_examples
```

可以设置环境变量：

```sh
AI_EXAMPLES_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution/EdgeAI_X1_Plus/ai_examples
export AI_EXAMPLES_ROOT
```

如果只将 `ai_examples` 复制到板卡其他位置，则将 `AI_EXAMPLES_ROOT` 设置为复制后的实际路径。

主要脚本会根据自身所在位置查找相关模型和资源，因此不要求仓库必须放在固定目录。

---

## 3. 目录说明

| 目录 | 说明 |
| :--- | :--- |
| `single_sensor/` | 8个单路摄像头AI模型 |
| `dual_sensors/` | 7个双路摄像头AI模型组合 |
| `extensions/` | 单路、双路及视频链路的启动、停止、状态检查、RTSP输出和录像控制脚本 |
| `extensions/board_support/` | 板端视频初始化脚本、Lua资源、RTSP/录像程序及参考源码 |
| `external_video/` | MP4视频文件和RTSP网络视频的解码、AI推理及EFM输出功能 |

具体使用方法请查看对应目录中的 README。

---

## 4. 首次准备

### 4.1 设置示例目录

将 `AI_EXAMPLES_ROOT` 设置为实际的 `ai_examples` 路径：

```sh
AI_EXAMPLES_ROOT=<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples
export AI_EXAMPLES_ROOT
```

例如：

```sh
AI_EXAMPLES_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution/EdgeAI_X1_Plus/ai_examples
export AI_EXAMPLES_ROOT
```

### 4.2 设置运行数据目录

建议将日志、录像和临时输出保存在独立目录：

```sh
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data
export STATE_ROOT
```

使用独立运行目录可以避免日志和录像混入程序文件，也方便统一清理和备份。

### 4.3 设置执行权限

首次克隆、复制、解压或覆盖文件后，执行：

```sh
find "$AI_EXAMPLES_ROOT" \
  -type f \
  -name '*.sh' \
  -exec chmod 755 {} +

find "$AI_EXAMPLES_ROOT" \
  -type f \
  -path '*/bin/*' \
  -exec chmod 755 {} +

find "$AI_EXAMPLES_ROOT" \
  -type f \
  -path '*/tools/*' \
  -exec chmod 755 {} +
```

### 4.4 检查存储空间

运行模型和录像前，建议检查数据目录所在分区：

```sh
mkdir -p "$STATE_ROOT"
df -h "$STATE_ROOT"
```

录像和外部视频处理结果可能持续占用存储空间，请确保目标分区容量充足。

---

## 5. 基本使用流程

建议按照以下顺序使用本目录：

1. 将完整仓库克隆或复制到开发板；
2. 设置 `AI_EXAMPLES_ROOT`；
3. 设置 `STATE_ROOT`；
4. 设置脚本和程序的执行权限；
5. 根据需求选择单路、双路或外部视频功能；
6. 阅读对应模型或功能目录中的 `README_zh.md`；
7. 按照对应 README 启动功能；
8. 使用 VLC 或其他支持 RTSP 的播放器查看结果；
9. 测试完成后执行对应的停止脚本；
10. 停止录像后再复制或保存 MP4 文件。

具体启动参数、RTSP地址、录像位置和故障排查方法，以对应模型目录中的 README 为准。

---

## 6. 运行数据

运行过程中可能产生：

- AI运行日志；
- 视频链路日志；
- 模型输出；
- 单路录像；
- 双路录像；
- 外部视频处理结果；
- 临时运行状态。

这些内容不属于模型程序本身。

单路、双路和外部视频脚本均支持通过 `STATE_ROOT` 指定运行数据目录；部分外部视频功能还支持通过 `--out-dir` 单独指定输出目录。

建议统一设置：

```sh
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data
export STATE_ROOT
```

具体目录结构和文件名称请查看对应模型或功能目录中的 README。

复制板端录像前，应先执行对应停止脚本，使最后一个 MP4 文件完成封装。

---

## 7. 使用建议

- 首次运行前设置脚本和程序的执行权限；
- 运行前确认板卡存储空间充足；
- 双路功能运行前确认两个传感器和排线均已连接牢固；
- 切换单路、双路或外部视频功能前，先停止当前视频链路；
- 不建议在视频链路运行期间热切换底层 IAV、EFM或录像管线；
- 切换使用不同视频内存配置的模型时，建议停止功能后重启板卡；
- 复制录像文件前，先执行对应停止脚本；
- 不要删除模型目录中的模型、配置文件和运行库；
- Shell脚本应保持 LF 换行格式；
- 出现异常时，优先查看对应模型目录中的日志说明和故障排查内容。

视频画面达到指定帧率，不代表 AI 模型推理达到相同帧率。不同模型和双路组合会共享板卡计算、内存和视频处理资源。

---

## 8. 常见问题

### 脚本无法执行

重新设置执行权限，并确认脚本使用 LF 换行格式。

### 提示文件或目录不存在

检查：

```sh
echo "$AI_EXAMPLES_ROOT"
ls -la "$AI_EXAMPLES_ROOT"
```

确认 `AI_EXAMPLES_ROOT` 指向实际的 `ai_examples` 目录。

### VLC无法连接

检查：

- 电脑和开发板是否可以互相通信；
- RTSP地址、端口和路径是否正确；
- 对应视频服务是否已经启动；
- 对应日志中是否存在错误。

### 双路只有一路画面

检查：

- 两个传感器是否连接牢固；
- 两路录像文件是否都在增长；
- lane0和lane1日志是否持续输出。

停止当前功能并重启板卡后重新测试。

### MP4无法播放

可能是录像文件尚未完成封装。复制录像前，应先执行对应停止脚本。

### 存储空间不足

检查：

```sh
df -h
du -sh "$STATE_ROOT"
```

清理不再需要的日志、录像和测试输出，或者将 `STATE_ROOT` 设置到容量更大的分区。

---

## 9. 文档导航

### 单路模型

```text
single_sensor/<模型名称>/README_zh.md
```

### 双路模型

```text
dual_sensors/<模型组合>/README_zh.md
```

### 视频文件和网络视频分析

```text
external_video/README_zh.md
```

### 扩展控制脚本

```text
extensions/README_zh.md
```

### 板端支持文件

```text
extensions/board_support/README_zh.md
```

英文说明请查看对应目录中的：

```text
README_en.md
```

板卡连接、网络设置、SSH登录和开发环境信息以设备交付资料为准。
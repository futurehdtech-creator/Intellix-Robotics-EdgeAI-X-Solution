# YOLO26s 目标检测与跟踪

## 1. 模型说明

本示例使用 YOLO26s 模型，在 EdgeAI X1 Plus 开发板上进行单路目标检测与跟踪。模型可以显示检测框、类别和置信度，并为人员目标分配跟踪 ID。跟踪结果适合用于目标计数、轨迹分析等上层应用，但本示例不包含完整的业务统计逻辑。

## 2. 模型目录

用户克隆完整仓库后，本模型位于：

```text
<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples/single_sensor/yolo26s_det_track_416
```

普通用户运行摄像头示例时，建议使用统一入口：

```text
extensions/run_rtsp_record_ai.sh
```

该入口会准备视频链路、运行模型、启动带 AI 处理结果的 RTSP 视频输出，并在板端进行循环录像。

## 3. 运行前准备

### 3.1 硬件和环境要求

- EdgeAI X1 Plus 开发板；
- 已正确连接的摄像头；
- 可用的板端存储空间；
- 与开发板网络互通的电脑；
- VLC 或其他支持 RTSP 的播放器。

### 3.2 设置路径

以下示例假设完整仓库位于：

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

在开发板上执行：

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/single_sensor/yolo26s_det_track_416"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT
```

如果仓库位于其他目录，只需将 `REPOSITORY_ROOT` 改为实际路径。检查模型目录：

```sh
test -d "$MODEL_ROOT" && echo "model directory OK"
```

### 3.3 设置执行权限

首次克隆、复制、解压或覆盖文件后执行：

```sh
chmod 755 \
  "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  "$AI_EXAMPLES_ROOT/extensions/status_rtsp_record_ai.sh" \
  "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"

find "$MODEL_ROOT" -type f -name '*.sh' -exec chmod 755 {} +
find "$MODEL_ROOT/bin" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/tools" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/scripts" \
  -type f -name '*.sh' -exec chmod 755 {} +
```

## 4. 启动模型

如果板卡刚运行过双路模型、外部视频、人脸马赛克或其他视频内存配置不同的功能，建议先停止原功能并重启板卡。重新登录后，再设置第 3.2 节中的路径变量。

```sh
AI_EXAMPLES_ROOT="$AI_EXAMPLES_ROOT" \
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  yolo26s_det_track_416 \
  1 \
  1 \
  8558 \
  /det
```

参数依次表示模型名称、Canvas ID、Stream ID、RTSP 端口和 RTSP 挂载路径。启动脚本会检查文件、准备视频链路、运行 AI、启动 RTSP 输出和循环录像，并执行状态自检。

## 5. 查看 AI 结果

假设开发板 IP 为 `10.0.0.2`，RTSP 地址为：

```text
rtsp://10.0.0.2:8558/det
```

如果板卡使用其他 IP，请替换为实际地址。

### 5.1 使用 VLC 图形界面

在 VLC 中选择“媒体 → 打开网络串流”，输入上述 RTSP 地址。

### 5.2 使用 VLC 命令行

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2:8558/det"
```

正常画面应显示：目标检测框、类别、置信度以及人员跟踪 ID。实际效果会受到光照、距离、遮挡、目标尺寸和运动模糊影响。

## 6. 录像、日志和输出

### 6.1 循环录像

录像目录：

```text
$STATE_ROOT/recordings/single/
```

录像文件通常为 `recD_*.mp4`。默认采用分段循环录像；复制录像前，应先停止模型，使最后一个 MP4 完成封装。

```sh
find "$STATE_ROOT/recordings/single" \
  -type f -name 'recD_*.mp4' -exec ls -lh {} \;
```

### 6.2 AI 日志

```text
$STATE_ROOT/logs/ai_yolo26s_det_track_416.log
```

```sh
tail -100 "$STATE_ROOT/logs/ai_yolo26s_det_track_416.log"
```

### 6.3 RTSP 和录像日志

```text
$STATE_ROOT/logs/loop_8558.log
```

```sh
tail -100 "$STATE_ROOT/logs/loop_8558.log"
```

### 6.4 AI 输出

```text
$STATE_ROOT/output/
```

## 7. 停止模型

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"
```

复制录像、切换模型或调整视频链路前，应先执行停止命令。

## 8. 将录像复制到电脑

以下示例假设开发板 IP 为 `10.0.0.2`、用户为 `root`，并使用默认 `STATE_ROOT`。

### 8.1 Windows PowerShell

```powershell
New-Item -ItemType Directory -Force "E:\edgeai_records\yolo26s_det_track_416"

scp `
  "root@10.0.0.2:/sdcard/mmcblk0p7/intellix-edgeai-data/recordings/single/recD_*.mp4" `
  "E:\edgeai_records\yolo26s_det_track_416\"
```

## 9. 可调参数

常用参数包括 CONF_THRESHOLD（默认 0.25）、TOP_K（默认 200）和 TRACK_CLASS_ID（默认 0，人员类别）。提高置信度阈值可减少误检，但可能增加漏检。

## 10. 技术说明

模型输入尺寸为 416×416；视频画面为 1920×1080。检测器支持 letterbox 预处理和 SDK MOT 跟踪。跟踪 ID 可能在遮挡、目标离场或重新进入画面后发生变化。

模型清单当前标注 `cv75_board_tested: false`，表示清单中的板卡验证状态尚未更新；发布前应以实际目标板验证结果为准。

## 11. 常见问题

### 11.1 脚本提示权限不足

重新执行第 3.3 节的权限命令，并检查：

```sh
ls -l \
  "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  "$MODEL_ROOT/run.sh"
```

### 11.2 提示模型文件不存在

```sh
ls -lh "$MODEL_ROOT/model/model.bin"
```

确认完整模型目录已复制到开发板。

### 11.3 环境预检查失败

```sh
"$MODEL_ROOT/preflight.sh" live
uname -m
ls -l /dev/cavalry /dev/iav
getconf GNU_LIBC_VERSION
```

本模型要求 AArch64 CV75 环境、匹配的板端驱动以及 glibc 2.38 或更高版本。

### 11.4 VLC 无法连接

确认电脑与开发板网络互通、板卡 IP 正确、端口 8558 正在监听，并检查 `$STATE_ROOT/logs/loop_8558.log`。

### 11.5 有视频但没有预期 AI 结果

确认画面内容符合模型用途，AI 进程仍在运行，日志持续更新，Canvas ID 和 Stream ID 正确，并检查阈值是否设置过高。

### 11.6 录像文件无法播放

先执行第 7 节的停止命令，使录像文件完成封装，再复制文件。

### 11.7 存储空间不足

```sh
df -h "$STATE_ROOT"
du -sh "$STATE_ROOT"
```

清理不再需要的日志、录像和测试输出。

## 12. 相关文件

| 文件 | 说明 |
| :--- | :--- |
| `manifest.json` | 模型、输入输出和运行环境信息 |
| `config/model.env` | 模型类型和运行程序配置 |
| `config/video.env` | 摄像头和 EFM 配置 |
| `run.sh` | 模型运行入口 |
| `preflight.sh` | 板卡环境检查 |
| `prepare_video.sh` | 视频资源准备 |
| `SHA256SUMS.txt` | 文件完整性校验信息 |

统一视频链路入口为 `extensions/run_rtsp_record_ai.sh`，状态与停止脚本分别为 `extensions/status_rtsp_record_ai.sh` 和 `extensions/stop_rtsp_record_ai.sh`。

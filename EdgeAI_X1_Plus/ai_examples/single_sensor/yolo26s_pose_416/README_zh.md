# YOLO26s 人体姿态估计

## 1. 模型说明

本示例使用 YOLO26s 模型，在 EdgeAI X1 Plus 开发板上进行单路人体姿态估计。

模型可以输出：

- 人体检测框；
- 17个人体关键点；
- 人体骨架连线；
- 关键点置信度。

模型输出的人体关键点可以作为动作分析、姿态判断和跌倒检测等应用的输入，但本示例本身不包含完整的动作识别或跌倒判断业务逻辑。

## 2. 模型目录

用户克隆完整仓库后，本模型位于：

```text
<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples/single_sensor/yolo26s_pose_416
```

普通用户运行摄像头示例时，建议使用：

```text
extensions/run_rtsp_record_ai.sh
```

该统一入口会准备视频链路、运行模型、启动 RTSP 输出并进行循环录像。

## 3. 运行前准备

### 3.1 硬件和环境要求

运行本示例需要：

- EdgeAI X1 Plus 开发板；
- 已正确连接的摄像头；
- 可用的板端存储空间；
- 与板卡网络互通的电脑；
- VLC 或其他支持 RTSP 的播放器。


### 3.2 设置路径

假设完整仓库位于：

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

在板卡上设置：

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/single_sensor/yolo26s_pose_416"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT
export AI_EXAMPLES_ROOT
export MODEL_ROOT
export STATE_ROOT
```

如果仓库位于其他目录，请将 `REPOSITORY_ROOT` 修改为实际路径。

检查模型目录：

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
```

设置模型脚本权限：

```sh
find "$MODEL_ROOT" \
  -type f \
  -name '*.sh' \
  -exec chmod 755 {} +
```

设置模型程序和工具权限：

```sh
find "$MODEL_ROOT/bin" \
  -type f \
  -exec chmod 755 {} +

find "$MODEL_ROOT/tools" \
  -type f \
  -exec chmod 755 {} +
```

设置板端支持程序权限：

```sh
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" \
  -type f \
  -exec chmod 755 {} +

find "$AI_EXAMPLES_ROOT/extensions/board_support/scripts" \
  -type f \
  -name '*.sh' \
  -exec chmod 755 {} +
```

## 4. 启动模型

如果板卡刚刚运行过双路模型、外部视频功能、人脸马赛克功能或其他视频内存配置不同的模型，建议先停止原功能并重启板卡：

```sh
sync
reboot
```

重新登录板卡后，需要重新设置路径变量。

启动人体姿态估计：

```sh
AI_EXAMPLES_ROOT="$AI_EXAMPLES_ROOT" \
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  yolo26s_pose_416 \
  1 \
  1 \
  8560 \
  /pose
```

该命令会完成：

1. 检查必要文件；
2. 准备板端视频链路；
3. 启动 YOLO26s 人体姿态估计；
4. 将 AI 结果绘制到视频画面；
5. 启动 RTSP 视频输出；
6. 启动板端循环录像；
7. 检查模型、RTSP 和录像状态。

启动完成后，脚本应显示检查结果。正常情况下不应出现失败项。

## 5. 查看 AI 结果

假设板卡 IP 为：

```text
10.0.0.2
```

RTSP 地址为：

```text
rtsp://10.0.0.2:8560/pose
```

如果板卡使用其他 IP 地址，请替换为实际地址。

### 5.1 使用 VLC 图形界面

在 VLC 中选择：

```text
媒体 → 打开网络串流
```

输入：

```text
rtsp://10.0.0.2:8560/pose
```

### 5.2 使用 VLC 命令行

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2:8560/pose"
```

正常画面应显示：

- 人体检测框；
- 17 个人体关键点；
- 人体骨架连线。

模型效果可能受到光照、距离、遮挡、人物大小和运动模糊影响。

## 6. 录像、日志和输出

### 6.1 循环录像

```text
$STATE_ROOT/recordings/single/
```

录像文件通常为：

```text
recD_*.mp4
```

默认情况下：

- 每段录像约 5 秒；
- 最多保留 5 段；
- 超出数量后循环覆盖较早的录像。

检查录像：

```sh
find "$STATE_ROOT/recordings/single" \
  -type f \
  -name 'recD_*.mp4' \
  -exec ls -lh {} \;
```

复制录像前，应先停止模型和录像功能。

### 6.2 AI 日志

```text
$STATE_ROOT/logs/ai_yolo26s_pose_416.log
```

查看：

```sh
tail -100 \
  "$STATE_ROOT/logs/ai_yolo26s_pose_416.log"
```

### 6.3 RTSP 和录像日志

```text
$STATE_ROOT/logs/loop_8560.log
```

查看：

```sh
tail -100 \
  "$STATE_ROOT/logs/loop_8560.log"
```

### 6.4 AI 输出

```text
$STATE_ROOT/output/
```

## 7. 停止模型

测试完成后执行：

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"
```
停止脚本会尝试正常结束录像程序，使最后一个 MP4 文件完成封装。
复制录像文件或切换其他模型前，应先执行停止命令。

## 8. 将录像复制到电脑

以下示例假设：

```text
板卡 IP：10.0.0.2
板卡用户：root
STATE_ROOT：/sdcard/mmcblk0p7/intellix-edgeai-data
```

### 8.1 Windows PowerShell

创建本地目录：

```powershell
New-Item `
  -ItemType Directory `
  -Force `
  "E:\edgeai_records\pose"
```

复制录像：

```powershell
scp `
  "root@10.0.0.2:/sdcard/mmcblk0p7/intellix-edgeai-data/recordings/single/recD_*.mp4" `
  "E:\edgeai_records\pose\"
```

如果板卡 IP、用户或 `STATE_ROOT` 不同，请替换为实际值。

## 9. 可调参数

人体检测置信度默认值：

```text
0.45
```

人体关键点置信度默认值：

```text
0.25
```

如需临时修改，可以在启动前设置：

```sh
POSE_CONF_THRESHOLD=0.45
KPT_THRESHOLD=0.25

export POSE_CONF_THRESHOLD
export KPT_THRESHOLD
```

然后执行正常启动命令。

提高阈值可以减少低置信度结果，但可能漏掉较小、遮挡或不清晰的人体。

降低阈值可以显示更多结果，但可能增加误检和不稳定关键点。

## 10. 技术说明

- 视频画面为 1920×1080；
- 模型输入尺寸为 416×416；
- 视频分辨率不等于模型输入尺寸；
- 视频输出帧率不等于 AI 实际推理帧率；
- 模型输出 17 个人体关键点；
- 模型不直接提供动作分类；
- 模型不直接提供跌倒告警；
- 姿态判断、动作识别和跌倒检测需要额外业务逻辑；
- 模型效果受光照、距离、遮挡和运动模糊影响；
- 实际性能和资源占用以目标板测试结果为准。

## 11. 常见问题

### 11.1 脚本提示权限不足

重新执行“设置执行权限”中的命令。

检查：

```sh
ls -l \
  "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  "$MODEL_ROOT/run.sh"
```

### 11.2 提示模型文件不存在

检查：

```sh
ls -lh "$MODEL_ROOT/model/model.bin"
```

确认完整模型目录已经复制到开发板。

### 11.3 环境预检查失败

单独执行：

```sh
"$MODEL_ROOT/preflight.sh" live
```

检查：

```sh
uname -m
ls -l /dev/cavalry /dev/iav
getconf GNU_LIBC_VERSION
```

该模型要求 AArch64 CV75 环境和匹配的板端驱动。

### 11.4 VLC 无法连接

检查：

- 电脑和开发板是否网络互通；
- 板卡 IP 是否正确；
- 端口 8560 是否监听；
- 视频服务进程是否运行；
- `loop_8560.log` 中是否存在错误。

### 11.5 有视频但没有人体关键点

检查：

- 画面中是否存在清晰、完整的人体；
- 人体是否过小或被严重遮挡；
- AI 进程是否仍在运行；
- AI 日志是否持续更新；
- Canvas ID 和 Stream ID 是否正确；
- 置信度是否设置过高。

### 11.6 录像文件无法播放

先停止模型：

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"
```

再复制录像文件。

### 11.7 存储空间不足

检查：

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
| `SHA256SUMS.txt` | 文件完整性校验 |

统一视频链路入口：

```text
extensions/run_rtsp_record_ai.sh
```

状态检查脚本：

```text
extensions/status_rtsp_record_ai.sh
```

停止脚本：

```text
extensions/stop_rtsp_record_ai.sh
```

板卡连接、网络设置和 SSH 登录信息以设备交付资料为准。

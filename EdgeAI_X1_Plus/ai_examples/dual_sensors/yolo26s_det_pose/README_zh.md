# YOLO26s 目标检测与人体姿态估计

## 1. 模型说明

本示例在两路独立摄像头画面上运行不同功能：lane0执行YOLO26s目标检测与跟踪，lane1执行YOLO26s人体姿态估计。

| 通道 | 摄像头 | 模型 | Canvas | Stream | RTSP地址 |
| :--- | :--- | :--- | ---: | ---: | :--- |
| cam0 / lane0 | IMX678 | YOLO26s目标检测与跟踪 | 0 | 0 | `rtsp://<BOARD_IP>:8560/cam0` |
| cam1 / lane1 | IMX662 | YOLO26s人体姿态估计 | 1 | 1 | `rtsp://<BOARD_IP>:8561/cam1` |

两路视频来自两个独立摄像头，不是同一画面的重复推理，也不是模型的 `batch=2` 推理。

## 2. 模型目录

用户克隆完整仓库后，本模型位于：

```text
<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples/dual_sensors/yolo26s_det_pose
```

`lane0/` 和 `lane1/` 分别保存两路摄像头对应的模型和运行文件。普通用户应使用统一入口：

```text
extensions/run_dual_all.sh
```

该入口会准备双路视频链路、运行两路AI模型、启动两路带AI处理结果的RTSP视频输出，并在板端进行循环录像。不要分别执行lane0和lane1中的 `prepare_video.sh`。

## 3. 运行前准备

### 3.1 硬件和环境要求

- EdgeAI X1 Plus开发板；
- 已正确连接的IMX678和IMX662摄像头；
- 可用的板端存储空间；
- 与开发板网络互通的电脑；
- VLC或其他支持RTSP的播放器。

### 3.2 设置路径

以下示例假设完整仓库位于：

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

```sh
BOARD_ROOT=/sdcard/mmcblk0p7
REPOSITORY_ROOT="$BOARD_ROOT/Intellix-Robotics-EdgeAI-X-Solution"
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/dual_sensors/yolo26s_det_pose"
STATE_ROOT="$BOARD_ROOT/intellix-edgeai-data"

export BOARD_ROOT REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT
```

请将 `BOARD_ROOT` 设为板卡上实际存在的运行目录，启动脚本会在该目录下执行 `init.sh`。示例中的 p7 可以换成实际挂载点，例如 `/sdcard/mmcblk0p11`。`AI_EXAMPLES_ROOT` 指程序目录，如果将 `ai_examples` 直接复制到该分区，可设为 `"$BOARD_ROOT/ai_examples"`。`STATE_ROOT` 指录像和日志目录，可指定到其他可写的已挂载分区。

启动前检查运行目录和模型目录：

```sh
test -d "$BOARD_ROOT" && test -d "$MODEL_ROOT" && echo "board and model directories OK"
```

### 3.3 设置执行权限

首次克隆、复制、解压或覆盖文件后执行：

```sh
chmod 755 \
  "$AI_EXAMPLES_ROOT/extensions/run_dual_all.sh" \
  "$AI_EXAMPLES_ROOT/extensions/stop_dual_all.sh"

find "$MODEL_ROOT" -type f -name '*.sh' -exec chmod 755 {} +
find "$MODEL_ROOT/lane0/bin" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/lane0/tools" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/lane1/bin" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/lane1/tools" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/scripts" \
  -type f -name '*.sh' -exec chmod 755 {} +
```

## 4. 启动模型

如果板卡刚运行过单路模型、外部视频、人脸马赛克或其他视频内存配置不同的功能，建议先停止原功能并重启板卡。重新登录后，再设置第3.2节中的路径变量。

```sh
BOARD_ROOT="$BOARD_ROOT" \
AI_EXAMPLES_ROOT="$AI_EXAMPLES_ROOT" \
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/run_dual_all.sh" \
  yolo26s_det_pose \
  8560 \
  8561
```

参数依次表示双路模型名称、cam0端口和cam1端口。该命令会启动双路视频、两路AI、两路带AI处理结果的RTSP视频和板端循环录像。启动完成后不应出现失败项。

再次运行启动脚本会清理双路录像目录中的旧录像，需要保留的录像应提前复制。

## 5. 查看AI结果

假设开发板IP为 `10.0.0.2`：

```text
cam0：rtsp://10.0.0.2:8560/cam0
cam1：rtsp://10.0.0.2:8561/cam1
```

### 5.1 使用VLC图形界面

在VLC中选择“媒体 → 打开网络串流”，分别输入两路RTSP地址。

### 5.2 使用VLC命令行

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2:8560/cam0"
vlc --rtsp-tcp "rtsp://10.0.0.2:8561/cam1"
```

- cam0预期显示：目标检测框、类别、置信度和人员跟踪 ID；
- cam1预期显示：人体检测框、17个人体关键点和骨架连线。

模型效果可能受到光照、距离、遮挡、目标尺寸和运动模糊影响。

## 6. 录像、日志和输出

### 6.1 双路循环录像

```text
$STATE_ROOT/recordings/dual/
```

cam0录像为 `c0_*.mp4`，cam1录像为 `c1_*.mp4`。默认每路最多保留6段、每段约10秒，并分别覆盖本路较早的录像。

```sh
find "$STATE_ROOT/recordings/dual" \
  -type f -name '*.mp4' -exec ls -lh {} \;
```

### 6.2 AI日志

```text
$STATE_ROOT/logs/dual_yolo26s_det_pose/lane0.log
$STATE_ROOT/logs/dual_yolo26s_det_pose/lane1.log
```

```sh
tail -100 "$STATE_ROOT/logs/dual_yolo26s_det_pose/lane0.log"
tail -100 "$STATE_ROOT/logs/dual_yolo26s_det_pose/lane1.log"
```

### 6.3 RTSP和录像日志

```text
$STATE_ROOT/logs/dual_yolo26s_det_pose/loop_cam0.log
$STATE_ROOT/logs/dual_yolo26s_det_pose/loop_cam1.log
```

### 6.4 AI输出

```text
$STATE_ROOT/logs/dual_yolo26s_det_pose/lane0/
$STATE_ROOT/logs/dual_yolo26s_det_pose/lane1/
```

## 7. 停止模型

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_dual_all.sh"
```

停止脚本会结束两路AI、RTSP和循环录像程序，并使最后一段MP4完成封装。复制录像或切换模型前，应先执行停止命令。

## 8. 将录像复制到电脑

### 8.1 Windows PowerShell

```powershell
New-Item -ItemType Directory -Force "E:\edgeai_records\yolo26s_det_pose"

$BoardStateRoot = "/sdcard/mmcblk0p7/intellix-edgeai-data"
scp `
  "root@10.0.0.2:${BoardStateRoot}/recordings/dual/*.mp4" `
  "E:\edgeai_records\yolo26s_det_pose\"
```

在板卡上执行 `echo "$STATE_ROOT"`，将输出填入 PowerShell 的 `$BoardStateRoot`。板卡 IP 或 SSH 用户与示例不同时，也要替换。

## 9. 可调参数

lane0可使用 `CONF_THRESHOLD`、`TOP_K` 和 `TRACK_CLASS_ID` 调整检测与跟踪；lane1可使用 `POSE_CONF_THRESHOLD`（默认0.45）和 `KPT_THRESHOLD`（默认0.25）调整姿态结果。

## 10. 技术说明

- lane0使用canvas0和stream0；
- lane1使用canvas1和stream1；
- 两路AI共享VP、DDR和CPU资源；
- 不保证两路AI都达到30 FPS；
- 两路OSD使用不同显示缓冲区，避免结果相互影响；
- 视频画面均为1920×1080；
- 视频输出帧率不等于AI实际推理帧率；
- 两路模型输入均为416×416。姿态模型只输出人体关键点和骨架，不直接提供动作分类或跌倒告警。
- 实际性能和资源占用以目标板测试结果为准。

## 11. 常见问题

### 11.1 脚本提示权限不足

重新执行第3.3节中的权限命令。

### 11.2 提示模型文件不存在

```sh
ls -lh "$MODEL_ROOT/lane0/model/model.bin"
ls -lh "$MODEL_ROOT/lane1/model/model.bin"
```

### 11.3 只有一路画面

检查两个摄像头及排线、两路RTSP端口，以及 `loop_cam0.log` 和 `loop_cam1.log`。建议停止后重启板卡并重新启动。

### 11.4 只有一路显示AI结果

检查lane0和lane1日志是否持续更新。

### 11.5 VLC无法连接

检查电脑与开发板网络、板卡IP、两个RTSP端口和对应日志。

### 11.6 录像文件无法播放

先执行第7节的停止命令，使MP4完成封装，再复制录像。

### 11.7 存储空间不足

```sh
df -h "$STATE_ROOT"
du -sh "$STATE_ROOT"
```

## 12. 相关文件

| 文件 | 说明 |
| :--- | :--- |
| `manifest.json` | 双路模型组合和视频映射信息 |
| `config/video.env` | 双路摄像头配置 |
| `run_dual.sh` | 两路AI运行入口 |
| `preflight.sh` | 双路运行环境检查 |
| `prepare_video.sh` | 双路视频资源准备 |
| `lane0/` | 第一路模型和运行文件 |
| `lane1/` | 第二路模型和运行文件 |
| `SHA256SUMS.txt` | 文件完整性校验信息 |

统一启动和停止脚本分别为 `extensions/run_dual_all.sh` 和 `extensions/stop_dual_all.sh`。

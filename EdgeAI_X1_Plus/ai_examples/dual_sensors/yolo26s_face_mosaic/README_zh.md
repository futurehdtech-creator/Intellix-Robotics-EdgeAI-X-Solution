# YOLO26s 双路人脸检测与马赛克

## 1. 模型说明

本示例在 EdgeAI X1 Plus 开发板上同时处理两路摄像头画面，使用一个 YOLO26s 人脸检测进程分别处理两个摄像头，并通过两路 EFM 输出在人脸区域添加马赛克。

| 通道 | 摄像头 | 功能 | Canvas | Stream | RTSP地址 |
| :--- | :--- | :--- | ---: | ---: | :--- |
| cam0 | IMX678 | 人脸检测与马赛克 | 0 | 0 | `rtsp://<BOARD_IP>/stream1` |
| cam1 | IMX662 | 人脸检测与马赛克 | 1 | 1 | `rtsp://<BOARD_IP>/stream2` |

马赛克效果会受到人脸尺寸、角度、遮挡、光照和运动模糊影响，不能视为绝对匿名化保证。

## 2. 模型目录

```text
<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples/dual_sensors/yolo26s_face_mosaic
```

本模型使用专用双路EFM流程，不能使用普通双路模型的 `extensions/run_dual_all.sh`，也不能与普通单路、双路OSD或外部视频EFM功能同时运行。

## 3. 运行前准备

### 3.1 硬件和环境要求

- EdgeAI X1 Plus开发板；
- 已正确连接的IMX678和IMX662摄像头；
- `/dev/iav` 和 `/dev/cavalry` 可用；
- 与开发板网络互通并安装VLC或FFmpeg的电脑；
- 当前没有其他功能占用EFM或视频内存。

### 3.2 设置路径

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/dual_sensors/yolo26s_face_mosaic"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT
mkdir -p "$STATE_ROOT/logs" "$STATE_ROOT/output"
```

### 3.3 设置执行权限

```sh
find "$MODEL_ROOT" -type f -name '*.sh' -exec chmod 755 {} +
find "$MODEL_ROOT/bin" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/tools" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" -type f -exec chmod 755 {} +
```

## 4. 启动模型

建议先停止其他视频功能并重启板卡。重新登录后设置第3.2节中的变量，然后初始化两个传感器：

```sh
cd /sdcard/mmcblk0p7
init.sh --na
test_aaa_service -a &
sleep 1
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0
```

准备双路EFM资源并启动模型：

```sh
RESOURCE_CFG="$AI_EXAMPLES_ROOT/extensions/dual_face_efm.lua" \
"$MODEL_ROOT/prepare_video.sh" --takeover

nohup env OUTPUT_DIR="$STATE_ROOT/output" \
  "$MODEL_ROOT/run_dual.sh" live \
  > "$STATE_ROOT/logs/dual_face.log" 2>&1 &

echo $! > "$STATE_ROOT/yolo26s_face_mosaic.pid"
```

如果板端 `rtsp_server` 尚未运行，再启动一次，不要重复启动多个实例：

```sh
if ! ps | grep '[r]tsp_server' >/dev/null 2>&1; then
  rtsp_server &
  sleep 3
fi
```

## 5. 查看AI结果

```text
cam0：rtsp://10.0.0.2/stream1
cam1：rtsp://10.0.0.2/stream2
```

### 5.1 使用VLC图形界面

在VLC中选择“媒体 → 打开网络串流”，分别输入两路地址。

### 5.2 使用VLC命令行

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2/stream1"
vlc --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

正常情况下，两路画面中的人脸区域都应显示马赛克。

## 6. 录像、日志和输出

### 6.1 电脑端录像

该专用EFM流程不使用普通双路模型的板端循环录像。可在电脑的两个PowerShell窗口分别执行：

```powershell
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream1" -c copy -t 60 "E:\edgeai_records\face_cam0.mp4"
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream2" -c copy -t 60 "E:\edgeai_records\face_cam1.mp4"
```

### 6.2 AI日志

```text
$STATE_ROOT/logs/dual_face.log
```

```sh
tail -100 "$STATE_ROOT/logs/dual_face.log"
```

### 6.3 AI输出

```text
$STATE_ROOT/output/
```

## 7. 停止模型

```sh
if test -f "$STATE_ROOT/yolo26s_face_mosaic.pid"; then
  kill "$(cat "$STATE_ROOT/yolo26s_face_mosaic.pid")" 2>/dev/null || true
  rm -f "$STATE_ROOT/yolo26s_face_mosaic.pid"
fi

pkill -f face_mask_efm 2>/dev/null || true
```

仅当 `rtsp_server` 没有被其他功能使用时，才停止它：

```sh
pkill -f rtsp_server 2>/dev/null || true
```

## 8. 将录像复制到电脑

本模型默认采用电脑端FFmpeg录像，录像已经保存在电脑中，不需要再从板卡复制。

## 9. 可调参数

主要参数位于 `config/face.ini`，包括人脸置信度、NMS阈值、马赛克网格和队列深度。建议先使用默认值验证，再根据漏检、误检和遮挡效果调整。

## 10. 技术说明

- 两路视频均为1920×1080，模型输入为416×416；
- 一个进程处理两个摄像头并维护两路EFM输出；
- 同一编码stream不能同时由多个EFM feeder占用；
- EFM流程不能与普通OSD视频链路混用；
- 马赛克只覆盖被成功检测到的人脸；
- 实际效果和性能以目标板测试结果为准。

## 11. 常见问题

### 11.1 无法申请EFM或视频内存

停止其他AI/EFM功能，必要时重启板卡后重新执行本流程。

### 11.2 VLC没有画面

检查EFM资源准备是否成功、`rtsp_server` 是否运行，以及板卡IP是否正确。

### 11.3 有画面但没有马赛克

检查 `dual_face.log` 中frames和faces是否持续更新，并确认当前观看的是EFM输出流。

### 11.4 FFmpeg无法执行

确认电脑已安装FFmpeg并加入PATH。RTSP地址应写成 `rtsp://`，不要添加反斜杠。

## 12. 相关文件

| 文件 | 说明 |
| :--- | :--- |
| `manifest.json` | 双路人脸模型和视频映射信息 |
| `config/face.ini` | 人脸检测、马赛克和双路输入配置 |
| `run_dual.sh` | 双路人脸模型入口 |
| `prepare_video.sh` | 双路EFM资源准备 |
| `extensions/dual_face_efm.lua` | 双路EFM视频资源 |
| `SHA256SUMS.txt` | 文件完整性校验信息 |

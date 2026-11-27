# YOLOv8n 人脸检测与马赛克

## 1. 模型说明

本示例使用 YOLOv8n 人脸检测模型，在 EdgeAI X1 Plus 开发板上检测单路摄像头画面中的人脸，并通过 EFM 视频链路对检测区域进行马赛克处理。

该功能用于演示实时人脸区域遮挡，不应视为绝对匿名化方案。检测漏检、遮挡、侧脸、运动模糊或视频链路异常都可能导致部分人脸未被遮挡，实际应用需要结合业务要求进行充分验证。

## 2. 模型目录

```text
<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples/single_sensor/yolov8n_face_mosaic_416
```

本模型使用专用 EFM 流程，不能使用普通单路模型的 `extensions/run_rtsp_record_ai.sh`，也不能与普通 OSD、双路或外部视频 EFM 链路同时运行。

## 3. 运行前准备

### 3.1 硬件和环境要求

- EdgeAI X1 Plus 开发板；
- 已正确连接的摄像头；
- `/dev/iav` 和 `/dev/cavalry` 可用；
- 与开发板网络互通并安装 VLC 或 FFmpeg 的电脑；
- 当前没有占用 EFM 或视频内存分区的其他功能。

### 3.2 设置路径

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/single_sensor/yolov8n_face_mosaic_416"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT

mkdir -p "$STATE_ROOT/logs" "$STATE_ROOT/output"
test -d "$MODEL_ROOT" && echo "model directory OK"
```

如果仓库位于其他目录，只需修改 `REPOSITORY_ROOT`。

### 3.3 设置执行权限

```sh
find "$MODEL_ROOT" -type f -name '*.sh' -exec chmod 755 {} +
find "$MODEL_ROOT/bin" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/tools" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/scripts" \
  -type f -name '*.sh' -exec chmod 755 {} +
```

## 4. 启动模型

建议从干净启动状态运行。若板卡此前运行过其他视频功能，先停止相关进程并重启板卡，然后重新设置第 3.2 节的变量。

先初始化当前板卡已经验证的传感器与 3A 服务。以下命令对应 IMX678 + IMX662 配置；如果实际硬件不同，应使用设备交付资料中对应的传感器初始化参数，不能直接照搬：

```sh
init.sh --na
test_aaa_service -a &

modprobe imx678_mipi \
  vinc_id=0 addr=0x1a bus_id=3 lane=4

modprobe imx662_mipi \
  vinc_id=4 addr=0x1a bus_id=0
```

检查服务和驱动：

```sh
ps | grep '[t]est_aaa_service'
lsmod | grep -E 'imx678_mipi|imx662_mipi'
```

再执行模型环境检查和视频资源准备：

```sh
"$MODEL_ROOT/preflight.sh" live
"$MODEL_ROOT/prepare_video.sh" --takeover
```

再启动人脸马赛克模型：

```sh
nohup "$MODEL_ROOT/run.sh" live \
  > "$STATE_ROOT/logs/ai_face_n.log" 2>&1 &

echo $! > "$STATE_ROOT/yolov8n_face_mosaic_416.pid"
```

如模型包要求单独启动 `rtsp_server`，请按模型现有启动脚本或板卡交付环境提供的方式启动。不要同时启动普通单路、双路或外部视频 EFM 功能。

## 5. 查看 AI 结果

假设板卡 IP 为 `10.0.0.2`，EFM 输出通常通过以下地址查看：

```text
rtsp://10.0.0.2/stream2
```

### 5.1 使用 VLC 图形界面

在 VLC 中选择“媒体 → 打开网络串流”，输入上述地址。

### 5.2 使用 VLC 命令行

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

正常画面应在人脸区域显示马赛克。该效果会受到脸部尺寸、角度、遮挡、光照和运动模糊影响。

## 6. 录像、日志和输出

### 6.1 电脑端录像

该专用 EFM 流程当前不使用普通单路模型的板端循环录像。可在电脑上使用 FFmpeg 保存 RTSP 输出：

```powershell
ffmpeg `
  -rtsp_transport tcp `
  -i "rtsp://10.0.0.2/stream2" `
  -c copy `
  "E:\edgeai_records\yolov8n_face_mosaic_416.mp4"
```

结束录像时按 `q`，让 MP4 正常完成封装。

### 6.2 AI 日志

```text
$STATE_ROOT/logs/ai_face_n.log
```

```sh
tail -100 "$STATE_ROOT/logs/ai_face_n.log"
```

### 6.3 AI 输出

```text
$STATE_ROOT/output/
```

## 7. 停止模型

优先使用 PID 文件停止本次启动的模型：

```sh
if test -f "$STATE_ROOT/yolov8n_face_mosaic_416.pid"; then
  kill "$(cat "$STATE_ROOT/yolov8n_face_mosaic_416.pid")" 2>/dev/null || true
  rm -f "$STATE_ROOT/yolov8n_face_mosaic_416.pid"
fi
```

若模型进程仍存在，再检查并停止：

```sh
ps | grep '[f]ace_mask_efm'
pkill -f face_mask_efm 2>/dev/null || true
```

仅当 `rtsp_server` 是本次功能独占启动且没有其他业务使用时，才停止它：

```sh
pkill -f rtsp_server 2>/dev/null || true
```

## 8. 将录像复制到电脑

本模型默认采用电脑端 FFmpeg 录像，文件已经保存在执行 FFmpeg 的电脑中，无需再从板卡复制。如果自行把输出写到板卡，请先停止写入程序，再使用 `scp` 复制。

## 9. 可调参数

人脸检测阈值、马赛克区域和显示效果由模型配置及运行脚本控制。建议先使用默认参数完成验证，再依据漏检、误检和遮挡效果调整。调整后必须重新检查正脸、侧脸、远距离、遮挡和运动场景。

## 10. 技术说明

- 视频输入和输出为 1920×1080；
- 模型输入为 416×416；
- `config/video.env` 中 `EFM=1`，因此使用专用 EFM 视频链路；
- 模型最低要求 glibc 2.38；
- Manifest 中记录的 EFM ABI 仍需要在 CV75 目标环境持续验证；
- 当前 Manifest 标注 `cv75_board_tested: false`，发布前应按实际板卡测试结果更新；
- 马赛克只覆盖被成功检测到的人脸，不能保证任何情况下都实现匿名化。

## 11. 常见问题

### 11.1 `ea_env_open failed` 或 IAV 状态错误

通常表示视频链路尚未进入正确状态，或其他功能仍占用 IAV/EFM。停止其他视频功能，必要时重启板卡，再重新执行 `prepare_video.sh --takeover`。

### 11.2 EFM 或内存分区申请失败

确认没有普通单路、双路或外部视频功能在运行。不同视频内存配置之间切换时，建议重启板卡。

### 11.3 VLC 无法打开 `/stream2`

检查板卡网络、`rtsp_server` 进程、模型日志和端口监听状态，并确认使用的是板卡实际 IP。

### 11.4 有画面但没有马赛克

检查模型进程和 AI 日志，确保人脸足够清晰且尺寸合适，并确认当前视频确实来自 EFM 输出流。

### 11.5 脚本提示权限不足

重新执行第 3.3 节的权限命令。

## 12. 相关文件

| 文件 | 说明 |
| :--- | :--- |
| `manifest.json` | 模型、输入输出、验证状态和 EFM ABI 信息 |
| `config/model.env` | 模型和运行程序配置 |
| `config/video.env` | 单摄像头和 EFM 配置 |
| `run.sh` | 人脸马赛克运行入口 |
| `preflight.sh` | 板卡环境检查 |
| `prepare_video.sh` | EFM 视频链路准备 |
| `SHA256SUMS.txt` | 文件完整性校验信息 |

# 外部视频AI处理

## 1. 功能说明

本模块用于在 EdgeAI X1 Plus 开发板上分析摄像头以外的视频来源，包括：

- 存储在开发板上的MP4视频文件；
- 电脑、网络摄像头或其他设备发送的RTSP实时视频流。

外部视频经过解码和AI推理后，可以输出目标检测、人体姿态、实例分割、人脸马赛克或相对深度结果，并可将处理后的画面送入开发板EFM视频链路，通过板端RTSP服务查看。

```text
MP4文件或RTSP视频流
        ↓
     视频解码
        ↓
     AI模型推理
        ↓
   绘制AI处理结果
        ↓
   EFM视频链路（可选）
        ↓
  板端编码和RTSP视频输出
```

与其他示例的区别：

| 功能目录 | 视频来源 |
| :--- | :--- |
| `single_sensor/` | 开发板直接采集的一路摄像头画面 |
| `dual_sensors/` | 开发板直接采集的两路摄像头画面 |
| `external_video/` | MP4视频文件或网络RTSP视频流 |

## 2. 目录和模型

### 2.1 目录位置

用户克隆完整仓库后，本模块位于：

```text
<仓库克隆目录>/EdgeAI_X1_Plus/ai_examples/external_video
```

```text
external_video/
├── run_ext.sh
├── prepare_external_video_efm_imx678.sh
├── status_external_video_efm.sh
├── stop_external_video_efm.sh
├── ext_video_efm/
├── ext_video_efm_patch/
└── README_zh.md
```

| 文件或目录 | 说明 |
| :--- | :--- |
| `run_ext.sh` | 外部视频统一运行入口 |
| `prepare_external_video_efm_imx678.sh` | 准备IMX678和EFM输出链路 |
| `prepare_external_video_efm_virtual.sh` | 用 `ambds` 虚拟 VIN 准备 EFM 输出，支持 `--status` 检查 |
| `status_external_video_efm.sh` | 只读检查 IMX678 模式的 EFM 链路 |
| `stop_external_video_efm.sh` | 停止外部视频AI或完整EFM链路 |
| `ext_video_efm/` | 模型、运行库、配置及基础文件 |
| `ext_video_efm_patch/` | 当前外部视频处理程序及补充文件 |

普通用户只需要使用外层统一脚本，不需要直接操作内部基础包和补充包。
两种模式的 Lua 配置都位于相邻的 `ai_examples/extensions/` 目录，分别为 `ext_video_efm.lua`（IMX678）和 `ext_video_efm_virtual_1080p.lua`（虚拟 VIN）。复制到板卡时请保留该目录结构。

### 2.2 支持的模型

查看当前实际支持的模型：

```sh
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" list
```

| 模型ID | 功能 | 模型输入 |
| :--- | :--- | :--- |
| `yolo26n_det_416` | 轻量目标检测 | 416×416 |
| `yolo26s_det_416` | 目标检测 | 416×416 |
| `yolo26n_pose_416` | 轻量人体姿态估计 | 416×416 |
| `yolo26s_pose_416` | 人体姿态估计 | 416×416 |
| `yolo26s_seg_416` | 实例分割 | 416×416 |
| `yolo26s_face_mosaic_416` | 人脸检测与马赛克 | 416×416 |
| `yolov8n_face_mosaic_416` | 轻量人脸检测与马赛克 | 416×416 |
| `depth_anything_vits14_224` | 相对深度估计 | 224×224 |

外部视频目标检测模型不包含跟踪ID。需要目标跟踪时，请使用 `single_sensor/` 中对应模型。

## 3. 运行前准备

### 3.1 硬件和环境要求

- EdgeAI X1 Plus开发板；
- 可用的板端存储空间；
- `/dev/iav` 和 `/dev/cavalry` 可用；
- 板端具备所需的GStreamer运行环境；
- 与开发板网络互通的电脑；
- VLC或其他支持RTSP的播放器。

使用RTSP输入时，还需要一个可以向开发板提供RTSP视频流的设备或电脑。

### 3.2 设置路径

下面以完整仓库和运行数据都位于 `/sdcard/mmcblk0p7` 为例。`STORAGE_MOUNT` 填实际存储挂载点，`AI_EXAMPLES_ROOT` 填实际示例目录。程序和数据可以分开存放。比如 `ai_examples` 直接复制到 p11 时，将这两项分别设为 `/sdcard/mmcblk0p11` 和 `"$STORAGE_MOUNT/ai_examples"`。重新登录板卡后请重新设置变量。

```sh
STORAGE_MOUNT=/sdcard/mmcblk0p7
AI_EXAMPLES_ROOT="$STORAGE_MOUNT/Intellix-Robotics-EdgeAI-X-Solution/EdgeAI_X1_Plus/ai_examples"
EXTERNAL_VIDEO_ROOT="$AI_EXAMPLES_ROOT/external_video"
STATE_ROOT="$STORAGE_MOUNT/intellix-edgeai-data"
EXTERNAL_VIDEO_STATE="$STATE_ROOT/external_video"

if ! awk -v p="$STORAGE_MOUNT" '$2 == p {found=1} END {exit !found}' /proc/mounts; then
  echo "ERROR: $STORAGE_MOUNT is not mounted"
elif test -d "$EXTERNAL_VIDEO_ROOT" && mkdir -p "$EXTERNAL_VIDEO_STATE"; then
  export AI_EXAMPLES_ROOT EXTERNAL_VIDEO_ROOT STATE_ROOT EXTERNAL_VIDEO_STATE
  echo "external video directory OK"
else
  echo "ERROR: 未找到程序目录，或无法在已挂载分区创建数据目录"
fi
```

确认显示 `external video directory OK` 后再继续。`STATE_ROOT` 必须是绝对路径，虚拟 VIN 脚本会用它保存 AAA 和 RTSP 服务日志。

### 3.3 设置执行权限

首次克隆、复制、解压或覆盖文件后执行：

```sh
chmod 755 \
  "$EXTERNAL_VIDEO_ROOT/run_ext.sh" \
  "$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_imx678.sh" \
  "$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_virtual.sh" \
  "$EXTERNAL_VIDEO_ROOT/status_external_video_efm.sh" \
  "$EXTERNAL_VIDEO_ROOT/stop_external_video_efm.sh"

find "$EXTERNAL_VIDEO_ROOT/ext_video_efm" \
  -type f -name '*.sh' -exec chmod 755 {} +

find "$EXTERNAL_VIDEO_ROOT/ext_video_efm_patch" \
  -type f -name '*.sh' -exec chmod 755 {} +

find "$EXTERNAL_VIDEO_ROOT/ext_video_efm_patch/bin" \
  -type f -exec chmod 755 {} +

find "$EXTERNAL_VIDEO_ROOT/ext_video_efm_patch/tools" \
  -type f -exec chmod 755 {} +
```

### 3.4 检查模型和运行环境

```sh
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" list
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" check
```

正常情况下会显示程序版本，并包含：

```text
Base plugins load
```

## 4. 准备输入视频

### 4.1 使用开发板上的MP4文件

```sh
INPUT="$STORAGE_MOUNT/video/dance.mp4"
export INPUT

test -f "$INPUT" && echo "input MP4 OK"
```

如果 MP4 位于其他位置，请将 `INPUT` 改成板卡上的实际文件路径。

建议首次测试使用常见的H.264编码MP4文件。

### 4.2 使用RTSP网络视频

RTSP输入可以来自网络摄像头、电脑上的MediaMTX或其他RTSP设备。

假设电脑IP为 `10.0.0.4`，发布地址为：

```text
rtsp://10.0.0.4:8554/dance
```

在开发板上执行：

```sh
RTSP_INPUT=rtsp://10.0.0.4:8554/dance
export RTSP_INPUT

ping -c 2 10.0.0.4
```

RTSP地址不要添加反斜杠。应使用 `rtsp://`，不能写成 `rtsp\://`。

### 4.3 Windows电脑使用MediaMTX发布测试视频

如果电脑尚未配置MediaMTX：

1. 从MediaMTX官方发布页面下载Windows版本；
2. 解压到固定目录；
3. 确认目录中存在 `mediamtx.exe`；
4. 在该目录打开PowerShell。

启动MediaMTX：

```powershell
.\mediamtx.exe
```

保持该窗口运行。在另一个PowerShell窗口中使用FFmpeg循环推送MP4：

```powershell
ffmpeg `
  -hide_banner `
  -re `
  -stream_loop -1 `
  -i "E:\video\dance.mp4" `
  -map 0:v:0 `
  -an `
  -c:v libx264 `
  -preset veryfast `
  -tune zerolatency `
  -profile:v baseline `
  -bf 0 `
  -g 30 `
  -pix_fmt yuv420p `
  -f rtsp `
  -rtsp_transport tcp `
  "rtsp://127.0.0.1:8554/dance"
```

将输入文件改为实际路径。开发板访问时必须使用电脑的实际IP，不能使用 `127.0.0.1`。

## 5. 运行模式

| 模式 | 作用 | 需要模型 | 需要EFM链路 |
| :--- | :--- | :---: | :---: |
| `decode` | 只解码输入视频 | 否 | 否 |
| `infer` | 解码并进行AI推理 | 是 | 否 |
| `efm` | 解码、AI推理并送入板端EFM输出 | 是 | 是 |

建议按照 `decode → infer → efm` 的顺序测试，分别确认输入解码、AI推理以及EFM/RTSP输出。

## 6. 解码和推理测试

### 6.1 MP4解码测试

```sh
OUT="$EXTERNAL_VIDEO_STATE/mp4-decode-$(date +%H%M%S)"

"$EXTERNAL_VIDEO_ROOT/run_ext.sh" run \
  --mode decode \
  --decoder software \
  --source "$INPUT" \
  --frames 300 \
  --out-dir "$OUT"
```

### 6.2 RTSP解码测试

```sh
OUT="$EXTERNAL_VIDEO_STATE/rtsp-decode-$(date +%H%M%S)"

"$EXTERNAL_VIDEO_ROOT/run_ext.sh" run \
  --mode decode \
  --decoder software \
  --source "$RTSP_INPUT" \
  --frames 300 \
  --rtsp-latency-ms 500 \
  --out-dir "$OUT"
```

### 6.3 AI推理测试

以YOLO26n人体姿态模型和MP4输入为例：

```sh
OUT="$EXTERNAL_VIDEO_STATE/infer-pose-$(date +%H%M%S)"

"$EXTERNAL_VIDEO_ROOT/run_ext.sh" run \
  --mode infer \
  --model yolo26n_pose_416 \
  --decoder software \
  --source "$INPUT" \
  --frames 300 \
  --out-dir "$OUT"
```

RTSP输入时，将 `--source "$INPUT"` 替换为：

```sh
--source "$RTSP_INPUT" \
--rtsp-latency-ms 500
```

`infer` 模式执行 AI 推理，需要 IAV 已进入 PREVIEW 或 ENCODING，但不会把结果送入 EFM。若提示 `ea_env_open failed`，先按第 7 节准备板端视频链路再试。

## 7. 准备 EFM 输出链路

以 root 执行。两种模式任选一种，都将把外部 MP4 或 RTSP 的 AI 处理结果送到一路 1080p EFM（stream 1），用 VLC 打开板卡的 `/stream2`。准备脚本会重新配置 IAV，先停止当前运行的单路、双路、人脸马赛克或其他 EFM 功能。切换模式时，先按第 10.2 节停止当前链路，再重启板卡。

### 7.1 接有 IMX678

开发板需连接 IMX678。脚本会初始化 4K VIN 和 1080p EFM、分配 USR 内存并启动 RTSP 服务。

```sh
"$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_imx678.sh" --takeover &&
  "$EXTERNAL_VIDEO_ROOT/status_external_video_efm.sh"
```

### 7.2 无实体 sensor（虚拟 VIN）

固件需提供支持虚拟 VIN 的 `ambds` 模块。若要从 IMX678 模式切换，关机后断开 sensor，再开机并重新设置第 3.2 节变量。

```sh
"$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_virtual.sh" --takeover &&
  "$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_virtual.sh" --status
```

虚拟 VIN 负责让 IAV 进入预览，实际画面来自外部视频。准备脚本启动的 AAA 和 RTSP 服务日志位于 `$STATE_ROOT/external_video/`。

### 7.3 确认就绪

状态输出应包含 `candidate_1080p_efm=yes` 和 `READY=yes`。第一帧送入前 stream 1 可能显示 `STARTING`。链路就绪后，两种模式都继续第 8 节。

## 8. 运行EFM模式

### 8.1 MP4文件输入

```sh
OUT="$EXTERNAL_VIDEO_STATE/mp4-efm-$(date +%H%M%S)"

STATE_ROOT="$STATE_ROOT" \
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" run \
  --mode efm \
  --model yolo26n_pose_416 \
  --decoder software \
  --source "$INPUT" \
  --stream 1 \
  --frames 0 \
  --pipeline parallel \
  --queue-depth 1 \
  --decode-ahead 0 \
  --color-format rgb \
  --efm-me mapped \
  --copy-mode row \
  --out-dir "$OUT" \
  --output-url "rtsp://10.0.0.2/stream2"
```

对MP4文件，`--frames 0` 表示处理到文件结束后自动退出。

### 8.2 RTSP视频输入

```sh
OUT="$EXTERNAL_VIDEO_STATE/rtsp-efm-$(date +%H%M%S)"
LOG="${OUT}.log"

STATE_ROOT="$STATE_ROOT" \
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" run \
  --mode efm \
  --model yolo26n_pose_416 \
  --decoder software \
  --source "$RTSP_INPUT" \
  --stream 1 \
  --frames 0 \
  --rtsp-latency-ms 500 \
  --pipeline parallel \
  --queue-depth 1 \
  --decode-ahead 0 \
  --color-format rgb \
  --efm-me mapped \
  --copy-mode row \
  --out-dir "$OUT" \
  --output-url "rtsp://10.0.0.2/stream2" \
  > "$LOG" 2>&1 &

AI_PID=$!
echo "AI_PID=$AI_PID"
echo "LOG=$LOG"
```

对RTSP输入，`--frames 0` 表示持续处理，直到手动停止或输入结束。

```sh
sleep 10
grep -E 'attach EFM|processed=|ERROR' "$LOG" | head -20
```

正常情况下应出现 `attach EFM`、`processed=30` 等信息。

`--output-url` 只用于显示和记录预期的查看地址，不负责创建RTSP服务。RTSP服务由EFM准备脚本启动。

## 9. 查看AI处理结果

假设板卡IP为 `10.0.0.2`：

```text
rtsp://10.0.0.2/stream2
```

### 9.1 使用VLC图形界面

在VLC中选择“媒体 → 打开网络串流”，输入上述地址。

### 9.2 使用VLC命令行

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

正常情况下应显示外部输入视频和当前模型的AI处理结果。首次没有画面时，先确认日志中已经出现 `processed=30`。

## 10. 停止功能

### 10.1 只停止外部视频AI

保留EFM、编码和RTSP链路：

```sh
"$EXTERNAL_VIDEO_ROOT/stop_external_video_efm.sh"
```

### 10.2 停止完整外部视频链路

```sh
"$EXTERNAL_VIDEO_ROOT/stop_external_video_efm.sh" --all
```

该命令还会停止RTSP服务并使IAV返回IDLE。电脑端MediaMTX和FFmpeg可分别使用 `Ctrl+C` 停止。

## 11. 输出、日志和常用参数

### 11.1 输出目录

每次运行必须使用一个不存在的新输出目录。可以提前创建父目录，但不能重复使用已经包含 `frames.jsonl` 的运行目录。

```sh
mkdir -p "$EXTERNAL_VIDEO_STATE"
OUT="$EXTERNAL_VIDEO_STATE/test-$(date +%H%M%S)"
```

`frames.jsonl` 记录帧序号、输入时间戳、检测框、关键点、处理耗时和其他模型结果。

### 11.2 运行日志

```sh
grep -E \
  'APP_VERSION|RTSP_INPUT|H264_GUARD|attach EFM|processed=|ERROR' \
  "$LOG" | head -30

grep -E \
  'RTSP_HEALTH|EFM_AUDIT|PERF phase=final|PIPELINE |completed frames=' \
  "$LOG" | tail -10
```

### 11.3 常用参数

| 参数 | 说明 |
| :--- | :--- |
| `--mode decode` | 只进行视频解码 |
| `--mode infer` | 视频解码和AI推理 |
| `--mode efm` | 视频解码、AI推理和EFM输出 |
| `--model <ID>` | 使用的模型，通过 `list` 查看 |
| `--source <地址>` | MP4路径或RTSP地址 |
| `--decoder software` | 使用软件解码，当前只支持该模式 |
| `--stream 1` | 使用EFM stream 1 |
| `--frames 0` | MP4处理到结束；RTSP持续处理 |
| `--frames N` | 只处理前N帧 |
| `--out-dir <目录>` | 保存结果的新目录，运行前必须不存在 |
| `--rtsp-latency-ms 500` | RTSP抖动缓冲预算 |
| `--pipeline parallel` | 使用并行流水线 |
| `--queue-depth 1` | 流水线队列深度 |
| `--decode-ahead 0` | 解码预取帧数 |
| `--color-format rgb` | 模型预处理颜色格式 |
| `--efm-me mapped` | EFM运动估计数据访问方式 |
| `--copy-mode row` | 使用逐行复制 |
| `--conf 0.25` | AI置信度阈值 |
| `--output-url <地址>` | 记录预期地址，不创建RTSP服务 |
| `--save-nv12` | 保存处理后NV12，仅用于诊断 |
| `--save-decoded-nv12` | 保存解码后NV12，仅用于诊断 |

NV12文件会快速占用存储空间，普通测试不要启用。

## 12. 常见问题和相关文件

### 12.1 提示输出目录已存在

出现 `metadata exists or parent directory is not writable` 时，为本次运行生成新的输出目录，不要重复使用旧目录。

### 12.2 提示 `--source required`

```sh
printf 'INPUT=<%s>\n' "$INPUT"
printf 'RTSP_INPUT=<%s>\n' "$RTSP_INPUT"
```

确认相应变量不是空字符串。

### 12.3 提示 `ea_env_open failed`

按第 7 节中所选模式运行对应的状态检查。若检查失败，先处理报错，必要时重启板卡并按所选模式重新准备链路。

### 12.4 存储空间不足

```sh
df -h "$STATE_ROOT"
du -sh "$EXTERNAL_VIDEO_STATE"
```

清理不再需要的输出目录和诊断NV12文件。

### 12.5 RTSP输入无法连接

检查电脑与开发板网络、MediaMTX、FFmpeg推流、Windows防火墙、电脑IP以及RTSP地址格式。

### 12.6 VLC打不开处理结果

确认日志已出现 `processed=30`、EFM状态为 `READY=yes`、`rtsp_server` 正在运行，并使用板卡实际IP和 `/stream2`。

### 12.7 相关文件

| 文件 | 说明 |
| :--- | :--- |
| `run_ext.sh` | 外部视频统一入口 |
| `prepare_external_video_efm_imx678.sh` | 准备IMX678与EFM链路 |
| `prepare_external_video_efm_virtual.sh` | 用 `ambds` 虚拟 VIN 准备 EFM 输出，支持 `--status` 检查 |
| `status_external_video_efm.sh` | 只读检查 IMX678 模式的 EFM 链路 |
| `stop_external_video_efm.sh` | 停止AI或完整EFM链路 |
| `ext_video_efm/manifest.json` | 基础模型和运行环境信息 |
| `ext_video_efm_patch/manifest.json` | 当前程序版本和验证信息 |
| `ext_video_efm_patch/tools/` | 外部视频诊断工具 |

# External video AI processing

## 1. Function description

This module is used to analyze video sources other than cameras on the EdgeAI X1 Plus development board, including:

- MP4 video files stored on the development board;
- RTSP live video stream sent from a computer, webcam, or other device.

After external video is decoded and processed by AI, the pipeline can produce object-detection, human-pose, instance-segmentation, face-mosaic, or relative-depth results. Processed frames can then be sent to the development board's EFM video pipeline and viewed through the board-side RTSP service.

```text
MP4 file or RTSP video stream
        ↓
     Video decoding
        ↓
     AI model inference
        ↓
   Draw AI processing results
        ↓
   EFM video pipeline (optional)
        ↓
  Board-side encoding and RTSP video output
```

Differences from other examples:

| Function catalog | Video source |
| :--- | :--- |
| `single_sensor/` | A camera screen captured directly by the development board |
| `dual_sensors/` | Two-channel camera images collected directly by the development board |
| `external_video/` | MP4 video file or network RTSP video stream |

## 2. Catalog and model

### 2.1 Directory location

After the user clones the complete warehouse, this module is located at:

```text
<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples/external_video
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

| File or Directory | Description |
| :--- | :--- |
| `run_ext.sh` | External video unified operation entrance |
| `prepare_external_video_efm_imx678.sh` | Prepare IMX678 and EFM output links |
| `prepare_external_video_efm_virtual.sh` | Prepare EFM with `ambds` virtual VIN. Use `--status` to check readiness. |
| `status_external_video_efm.sh` | Check the EFM pipeline in IMX678 mode |
| `stop_external_video_efm.sh` | Stop external video AI or full EFM link |
| `ext_video_efm/` | Model, runtime library, configuration and basic files |
| `ext_video_efm_patch/` | Current external video processing programs and supplementary documentation |

Ordinary users only need to use the outer unified script and do not need to directly operate the internal basic package and supplementary package.
The Lua configurations are in the adjacent `ai_examples/extensions/` directory: `ext_video_efm.lua` for IMX678 and `ext_video_efm_virtual_1080p.lua` for virtual VIN. Preserve this directory layout when copying the examples to the board.

### 2.2 Supported models

Check out the currently supported models:

```sh
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" list
```

| Model ID | Function | Model input |
| :--- | :--- | :--- |
| `yolo26n_det_416` | Lightweight target detection | 416×416 |
| `yolo26s_det_416` | Target detection | 416×416 |
| `yolo26n_pose_416` | Lightweight human pose estimation | 416×416 |
| `yolo26s_pose_416` | Human pose estimation | 416×416 |
| `yolo26s_seg_416` | Instance splitting | 416×416 |
| `yolo26s_face_mosaic_416` | Face detection and mosaic | 416×416 |
| `yolov8n_face_mosaic_416` | Lightweight face detection and mosaic | 416×416 |
| `depth_anything_vits14_224` | Relative depth estimation | 224×224 |

External video object detection models do not include tracking IDs.

## 3. Preparation before operation

### 3.1 Hardware and environmental requirements

- EdgeAI X1 Plus development board;
- Available board-end storage space;
- `/dev/iav`and`/dev/cavalry`are available;
- The board end has the required GStreamer operating environment;
- A computer that communicates with the development board network;
- VLC or other RTSP-enabled player.

When using RTSP input, you also need a device or computer that can provide RTSP video streams to the development board.

### 3.2 Set path

This example puts the full repository and runtime data on `/sdcard/mmcblk0p7`. Set `STORAGE_MOUNT` to the actual data mount point and `AI_EXAMPLES_ROOT` to the actual examples directory. They can be on separate volumes. If you copied `ai_examples` directly to p11, set them to `/sdcard/mmcblk0p11` and `"$STORAGE_MOUNT/ai_examples"`, respectively. Set these variables again after logging back in to the board.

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
  echo "ERROR: Examples directory missing or cannot create data directory on the mounted volume"
fi
```

Continue after `external video directory OK` appears. `STATE_ROOT` must be an absolute path. The virtual VIN script uses it for AAA and RTSP service logs.

### 3.3 Set execution permissions

Run after the first clone, copy, extraction, or file replacement:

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

### 3.4 Check the model and running environment

```sh
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" list
"$EXTERNAL_VIDEO_ROOT/run_ext.sh" check
```

Normally the program version will be displayed and include:

```text
Base plugins load
```

## 4. Prepare to input video

### 4.1 Using MP4 files on the development board

```sh
INPUT="$STORAGE_MOUNT/video/dance.mp4"
export INPUT

test -f "$INPUT" && echo "input MP4 OK"
```

If the MP4 is stored elsewhere, set `INPUT` to its actual path on the board.

It is recommended to use common H.264 encoded MP4 files for the first test.

### 4.2 Using RTSP network video

RTSP input can come from a webcam, MediaMTX on your computer, or other RTSP devices.

Assume that the computer IP is`10.0.0.4`and the publishing address is:

```text
rtsp://10.0.0.4:8554/dance
```

Run on the development board:

```sh
RTSP_INPUT=rtsp://10.0.0.4:8554/dance
export RTSP_INPUT

ping -c 2 10.0.0.4
```

Do not add backslashes to the RTSP address.

### 4.3 Windows computers use MediaMTX to publish test videos

If the computer has not been configured with MediaMTX:

1. Download the Windows version from the official MediaMTX release page;
2. Unzip to a fixed directory;
3. Confirm that`mediamtx.exe`exists in the directory;
4. Open PowerShell in this directory.

Start MediaMTX:

```powershell
.\mediamtx.exe
```

Keep this window running.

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

Change the input file to the actual path.

## 5. Operation mode

| model | effect | Need model | Requires EFM link |
| :--- | :--- | :---: | :---: |
| `decode` | Only decode input video | no | no |
| `infer` | Decode and perform AI inference | yes | no |
| `efm` | Decoding, AI inference and sending to the board-side EFM output | yes | yes |

It is recommended to test in the order of`decode → infer → efm`to confirm input decoding, AI inference and EFM/RTSPoutput respectively.

## 6. Decoding and reasoning tests

### 6.1 MP4 decoding test

```sh
OUT="$EXTERNAL_VIDEO_STATE/mp4-decode-$(date +%H%M%S)"

"$EXTERNAL_VIDEO_ROOT/run_ext.sh" run \
  --mode decode \
  --decoder software \
  --source "$INPUT" \
  --frames 300 \
  --out-dir "$OUT"
```

### 6.2 RTSP decoding test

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

### 6.3 AI reasoning test

The following example uses the YOLO26n human-pose model with MP4 input:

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

For RTSP input, replace`--source "$INPUT"`with:

```sh
--source "$RTSP_INPUT" \
--rtsp-latency-ms 500
```

`infer` mode requires IAV to be in PREVIEW or ENCODING and performs AI inference without EFM output. If you see `ea_env_open failed`, prepare the board video pipeline in Section 7 and retry.

## 7. Prepare EFM output

Run as root and choose one of the two modes. Both send AI-processed frames from the external MP4 or RTSP input to a single 1080p EFM stream (stream 1), available in VLC at the board's `/stream2` endpoint. Preparation reconfigures IAV, so stop any single-camera, dual-camera, face mosaic, or other EFM pipeline first. When switching modes, stop the current pipeline as described in Section 10.2 and reboot the board.

### 7.1 With an IMX678 sensor

Connect an IMX678 sensor to the board. The script initializes the 4K VIN and 1080p EFM paths, allocates USR memory, and starts the RTSP server.

```sh
"$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_imx678.sh" --takeover &&
  "$EXTERNAL_VIDEO_ROOT/status_external_video_efm.sh"
```

### 7.2 Without a physical sensor (virtual VIN)

The board firmware must provide the `ambds` module with virtual VIN support. To switch from IMX678 mode, power down the board, disconnect the sensor, power up, and set the variables in Section 3.2 again.

```sh
"$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_virtual.sh" --takeover &&
  "$EXTERNAL_VIDEO_ROOT/prepare_external_video_efm_virtual.sh" --status
```

The virtual VIN brings IAV into preview. The external source supplies the actual video frames. The preparation script writes logs for the AAA and RTSP services it starts under `$STATE_ROOT/external_video/`.

### 7.3 Verify readiness

Check for `candidate_1080p_efm=yes` and `READY=yes`. Stream 1 may show `STARTING` before the first frame arrives. Once ready, continue to Section 8 for either mode.

## 8. Run EFM mode

### 8.1 MP4 file input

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

For MP4 files,`--frames 0`means it will automatically exit after processing the file.

### 8.2 RTSP video input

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

For RTSP input,`--frames 0`means continuous processing until manually stopped or the input ends.

```sh
sleep 10
grep -E 'attach EFM|processed=|ERROR' "$LOG" | head -20
```

Normally, status such as `attach EFM` and `processed=30` should appear.

`--output-url`is only used to display and record the expected viewing address and is not responsible for creating RTSP services.

## 9. View AI processing results

Assume that the board IP is`10.0.0.2`:

```text
rtsp://10.0.0.2/stream2
```

### 9.1 Using the VLC graphical interface

Select "Media → Open Network Streaming" in VLC and enter the above address.

### 9.2 Using the VLC command line

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

Normally, the display should show the external input video with the current model's AI results.

## 10. Stop function

### 10.1 Stop only external video AI

Preserve EFM, encoding and RTSP links:

```sh
"$EXTERNAL_VIDEO_ROOT/stop_external_video_efm.sh"
```

### 10.2 Stop the Complete External-Video Pipeline

```sh
"$EXTERNAL_VIDEO_ROOT/stop_external_video_efm.sh" --all
```

This command also stops the RTSP service and returns IAV to IDLE.

## 11. Output, logs and common parameters

### 11.1 Output directory

Each run must use a new output directory that does not exist.

```sh
mkdir -p "$EXTERNAL_VIDEO_STATE"
OUT="$EXTERNAL_VIDEO_STATE/test-$(date +%H%M%S)"
```

`frames.jsonl`records frame number, input timestamp, detection frame, key points, processing time and other model results.

### 11.2 Operation log

```sh
grep -E \
  'APP_VERSION|RTSP_INPUT|H264_GUARD|attach EFM|processed=|ERROR' \
  "$LOG" | head -30

grep -E \
  'RTSP_HEALTH|EFM_AUDIT|PERF phase=final|PIPELINE |completed frames=' \
  "$LOG" | tail -10
```

### 11.3 Commonly used parameters

| Parameter | Description |
| :--- | :--- |
| `--mode decode` | Only video decoding |
| `--mode infer` | Video decoding and AI inference |
| `--mode efm` | Video decoding, AI inference and EFM output |
| `--model <ID>` | Model to use; view available models with `list` |
| `--source <address>` | MP4 path or RTSP address |
| `--decoder software` | Use software decoding, currently only supports this mode |
| `--stream 1` | Using EFM stream 1 |
| `--frames 0` | MP4 is processed to the end; RTSP is processed continuously |
| `--frames N` | Only process the first N frames |
| `--out-dir <directory>` | New directory for saving results; it must not exist before startup |
| `--rtsp-latency-ms 500` | RTSP jitter buffer budget |
| `--pipeline parallel` | Use parallel pipelines |
| `--queue-depth 1` | Pipeline queue depth |
| `--decode-ahead 0` | Number of decoded prefetched frames |
| `--color-format rgb` | Model preprocessing color format |
| `--efm-me mapped` | EFM motion estimation data access method |
| `--copy-mode row` | Use line-by-line copy |
| `--conf 0.25` | AI confidence threshold |
| `--output-url <address>` | Record the expected URL; this does not create an RTSP service |
| `--save-nv12` | Save processed NV12 for diagnostic purposes only |
| `--save-decoded-nv12` | Save decoded NV12 for diagnostic purposes only |

NV12 files will quickly occupy storage space, so do not enable them for normal testing.

## 12. Frequently Asked Questions and Related Documents

### 12.1 Output Directory Already Exists

When`metadata exists or parent directory is not writable`occurs, generate a new output directory for this run and do not reuse the old directory.

### 12.2 Tips`--source required`

```sh
printf 'INPUT=<%s>\n' "$INPUT"
printf 'RTSP_INPUT=<%s>\n' "$RTSP_INPUT"
```

Confirm that the corresponding variable is not an empty string.

### 12.3 Tips`ea_env_open failed`

Run the status command for your chosen mode in Section 7. If the check fails, address the reported error, reboot if needed, and prepare the pipeline again using the same mode.

### 12.4 Insufficient storage space

```sh
df -h "$STATE_ROOT"
du -sh "$EXTERNAL_VIDEO_STATE"
```

Clean output directories and diagnostic NV12 files no longer needed.

### 12.5 RTSP input cannot connect

Check the computer and development board network, MediaMTX, FFmpeg streaming, Windows Firewall, computer IP and RTSP address format.

### 12.6 VLC cannot open processing results

Confirm that`processed=30`has appeared in the log, the EFM status is`READY=yes`,`rtsp_server`is running, and the actual IP of the board and`/stream2`are used.

### 12.7 Related documents

| File | Description |
| :--- | :--- |
| `run_ext.sh` | External video unified entrance |
| `prepare_external_video_efm_imx678.sh` | Prepare IMX678 and EFM link |
| `prepare_external_video_efm_virtual.sh` | Prepare EFM with `ambds` virtual VIN. Use `--status` to check readiness. |
| `status_external_video_efm.sh` | Check the EFM pipeline in IMX678 mode |
| `stop_external_video_efm.sh` | Stop AI or full EFM link |
| `ext_video_efm/manifest.json` | Basic model and operating environment information |
| `ext_video_efm_patch/manifest.json` | Current program version and verification information |
| `ext_video_efm_patch/tools/` | External video diagnostic tools |

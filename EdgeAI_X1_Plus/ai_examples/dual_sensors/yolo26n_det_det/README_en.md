# YOLO26n Dual-Channel Object Detection and Tracking

## 1. Model Description

This example processes two camera feeds simultaneously on the EdgeAI X1 Plus development board and runs the lightweight YOLO26n object detection and tracking model on each feed. Both channels display bounding boxes, classes, confidence scores, and person tracking IDs.

| Channel | Camera | Model | Canvas | Stream | RTSP URL |
| :--- | :--- | :--- | ---: | ---: | :--- |
| cam0 / lane0 | IMX678 | YOLO26n object detection and tracking | 0 | 0 | `rtsp://<BOARD_IP>:8560/cam0` |
| cam1 / lane1 | IMX662 | YOLO26n object detection and tracking | 1 | 1 | `rtsp://<BOARD_IP>:8561/cam1` |

The two video feeds come from independent cameras. They are neither duplicate inference on the same frame nor model inference with `batch=2`.

## 2. Model Directory

After cloning the complete repository, this model is located at:

```text
<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples/dual_sensors/yolo26n_det_det
```

`lane0/` and `lane1/` contain the model and runtime files for their respective cameras. Normal users should use the unified entry point:

```text
extensions/run_dual_all.sh
```

This entry point prepares the dual video pipeline, runs both AI models, starts two RTSP video streams with AI results, and performs loop recording on the board. Do not run `prepare_video.sh` separately in lane0 and lane1.

## 3. Prerequisites

### 3.1 Hardware and Environment Requirements

- EdgeAI X1 Plus development board;
- Correctly connected IMX678 and IMX662 cameras;
- Available storage space on the board;
- A computer with network access to the development board;
- VLC or another RTSP-compatible player.

### 3.2 Set Paths

The following example assumes that the complete repository is located at:

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

```sh
BOARD_ROOT=/sdcard/mmcblk0p7
REPOSITORY_ROOT="$BOARD_ROOT/Intellix-Robotics-EdgeAI-X-Solution"
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/dual_sensors/yolo26n_det_det"
STATE_ROOT="$BOARD_ROOT/intellix-edgeai-data"

export BOARD_ROOT REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT
```

Set `BOARD_ROOT` to an existing runtime directory on the board. The startup script runs `init.sh` from this directory. Replace p7 in the example with the actual mount point, such as `/sdcard/mmcblk0p11`. Set `AI_EXAMPLES_ROOT` to the examples directory. If you copied `ai_examples` directly to that partition, set it to `"$BOARD_ROOT/ai_examples"`. `STATE_ROOT` holds recordings and logs and can point to another writable mounted volume.

Check the runtime and model directories before starting:

```sh
test -d "$BOARD_ROOT" && test -d "$MODEL_ROOT" && echo "board and model directories OK"
```

### 3.3 Set Execute Permissions

Run the following commands after the first clone, copy, extraction, or file replacement:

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

## 4. Start the Models

If the board has just run a single-camera model, external video, face mosaic, or another function with a different video-memory configuration, stop it and reboot the board first. After logging in again, set the path variables from Section 3.2.

```sh
BOARD_ROOT="$BOARD_ROOT" \
AI_EXAMPLES_ROOT="$AI_EXAMPLES_ROOT" \
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/run_dual_all.sh" \
  yolo26n_det_det \
  8560 \
  8561
```

The arguments are the dual-model name, cam0 port, and cam1 port. The command starts dual video, both AI processes, two RTSP streams with AI results, and loop recording on the board. No failed item should appear after startup.

Running the startup script again clears old recordings from the dual-recording directory. Copy any recordings that must be retained beforehand.

## 5. View AI Results

Assuming that the development board IP address is `10.0.0.2`:

```text
cam0: rtsp://10.0.0.2:8560/cam0
cam1: rtsp://10.0.0.2:8561/cam1
```

### 5.1 VLC Graphical Interface

In VLC, select **Media > Open Network Stream** and enter each RTSP URL.

### 5.2 VLC Command Line

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2:8560/cam0"
vlc --rtsp-tcp "rtsp://10.0.0.2:8561/cam1"
```

- cam0 should display object bounding boxes, classes, confidence scores, and person tracking IDs;
- cam1 should display object bounding boxes, classes, confidence scores, and person tracking IDs.

Model results may be affected by lighting, distance, occlusion, object size, and motion blur.

## 6. Recordings, Logs, and Output

### 6.1 Dual-Channel Loop Recording

```text
$STATE_ROOT/recordings/dual/
```

cam0 recordings are named `c0_*.mp4` and cam1 recordings are named `c1_*.mp4`. By default, each channel retains up to six segments of approximately ten seconds and overwrites its own older recordings.

```sh
find "$STATE_ROOT/recordings/dual" \
  -type f -name '*.mp4' -exec ls -lh {} \;
```

### 6.2 AI Logs

```text
$STATE_ROOT/logs/dual_yolo26n_det_det/lane0.log
$STATE_ROOT/logs/dual_yolo26n_det_det/lane1.log
```

```sh
tail -100 "$STATE_ROOT/logs/dual_yolo26n_det_det/lane0.log"
tail -100 "$STATE_ROOT/logs/dual_yolo26n_det_det/lane1.log"
```

### 6.3 RTSP and Recording Logs

```text
$STATE_ROOT/logs/dual_yolo26n_det_det/loop_cam0.log
$STATE_ROOT/logs/dual_yolo26n_det_det/loop_cam1.log
```

### 6.4 AI Output

```text
$STATE_ROOT/logs/dual_yolo26n_det_det/lane0/
$STATE_ROOT/logs/dual_yolo26n_det_det/lane1/
```

## 7. Stop the Models

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_dual_all.sh"
```

The stop script ends both AI, RTSP, and loop-recording processes and finalizes the last MP4 segments. Stop the models before copying recordings or switching models.

## 8. Copy Recordings to a Computer

### 8.1 Windows PowerShell

```powershell
New-Item -ItemType Directory -Force "E:\edgeai_records\yolo26n_det_det"

$BoardStateRoot = "/sdcard/mmcblk0p7/intellix-edgeai-data"
scp `
  "root@10.0.0.2:${BoardStateRoot}/recordings/dual/*.mp4" `
  "E:\edgeai_records\yolo26n_det_det\"
```

Run `echo "$STATE_ROOT"` on the board and use the printed path for `$BoardStateRoot` in PowerShell. Replace the board IP address and SSH user if they differ from the example.

## 9. Adjustable Parameters

Common parameters include `CONF_THRESHOLD` (default: 0.25), `TOP_K` (default: 200), and `TRACK_CLASS_ID` (default: 0, the person class). These environment variables apply to both lane0 and lane1.

## 10. Technical Notes

- lane0 uses canvas 0 and stream 0;
- lane1 uses canvas 1 and stream 1;
- Both AI processes share VP, DDR, and CPU resources;
- Both AI processes are not guaranteed to reach 30 FPS;
- The two OSD paths use separate display buffers so their results do not interfere;
- Both video frames are 1920×1080;
- The video output frame rate is not the same as the actual AI inference rate;
- Both channels use 416×416 model input and support SDK MOT tracking. Tracking IDs are local to each channel; cross-camera identity association is not provided.
- Actual performance and resource usage must be measured on the target board.

## 11. Troubleshooting

### 11.1 Script Reports Insufficient Permissions

Repeat the permission commands in Section 3.3.

### 11.2 Model File Not Found

```sh
ls -lh "$MODEL_ROOT/lane0/model/model.bin"
ls -lh "$MODEL_ROOT/lane1/model/model.bin"
```

### 11.3 Only One Video Feed Is Available

Check both cameras and cables, both RTSP ports, and `loop_cam0.log` and `loop_cam1.log`. Stop the models, reboot the board, and start again if necessary.

### 11.4 Only One Channel Shows AI Results

Check whether the lane0 and lane1 logs continue to update.

### 11.5 VLC Cannot Connect

Check network connectivity between the computer and development board, the board IP address, both RTSP ports, and the corresponding logs.

### 11.6 Recording File Cannot Be Played

Run the stop command in Section 7 to finalize the MP4 file before copying it.

### 11.7 Insufficient Storage Space

```sh
df -h "$STATE_ROOT"
du -sh "$STATE_ROOT"
```

## 12. Related Files

| File | Description |
| :--- | :--- |
| `manifest.json` | Dual-model combination and video-mapping information |
| `config/video.env` | Dual-camera configuration |
| `run_dual.sh` | Dual-AI runtime entry point |
| `preflight.sh` | Dual-runtime environment check |
| `prepare_video.sh` | Dual-video resource preparation |
| `lane0/` | First-channel model and runtime files |
| `lane1/` | Second-channel model and runtime files |
| `SHA256SUMS.txt` | File-integrity verification information |

The unified startup and stop scripts are `extensions/run_dual_all.sh` and `extensions/stop_dual_all.sh`, respectively.

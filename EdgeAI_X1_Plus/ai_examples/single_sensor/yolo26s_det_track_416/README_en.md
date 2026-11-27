# YOLO26s Object Detection and Tracking

## 1. Model Description

This example uses the YOLO26s model for single-camera object detection and tracking on the EdgeAI X1 Plus development board. It displays bounding boxes, classes, and confidence scores, and assigns tracking IDs to people. Tracking results can support higher-level applications such as object counting and trajectory analysis, but this example does not include complete business-statistics logic.

## 2. Model Directory

After cloning the complete repository, this model is located at:

```text
<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples/single_sensor/yolo26s_det_track_416
```

For normal camera examples, use the unified entry point:

```text
extensions/run_rtsp_record_ai.sh
```

This entry point prepares the video pipeline, runs the model, starts an RTSP video stream with AI results, and performs loop recording on the board.

## 3. Prerequisites

### 3.1 Hardware and Environment Requirements

- EdgeAI X1 Plus development board;
- A correctly connected camera;
- Available storage space on the board;
- A computer with network access to the development board;
- VLC or another RTSP-compatible player.

### 3.2 Set Paths

The following example assumes that the complete repository is located at:

```text
/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
```

Run the following commands on the development board:

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/single_sensor/yolo26s_det_track_416"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT
```

If the repository is located elsewhere, change only `REPOSITORY_ROOT` to the actual path. Verify the model directory:

```sh
test -d "$MODEL_ROOT" && echo "model directory OK"
```

### 3.3 Set Execute Permissions

Run the following commands after the first clone, copy, extraction, or file replacement:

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

## 4. Start the Model

If the board has just run a dual-camera model, external video, face mosaic, or another function with a different video-memory configuration, stop the previous function and reboot the board first. After logging in again, set the path variables from Section 3.2.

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

The arguments are the model name, Canvas ID, Stream ID, RTSP port, and RTSP mount path. The launcher checks the files, prepares the video pipeline, runs AI, starts RTSP output and loop recording, and performs a status self-check.

## 5. View AI Results

Assuming that the development board IP address is `10.0.0.2`, the RTSP URL is:

```text
rtsp://10.0.0.2:8558/det
```

Replace the IP address if the board uses a different one.

### 5.1 VLC Graphical Interface

In VLC, select **Media > Open Network Stream**, then enter the RTSP URL above.

### 5.2 VLC Command Line

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2:8558/det"
```

The normal display should show object bounding boxes, classes, confidence scores, and person tracking IDs. Actual results are affected by lighting, distance, occlusion, object size, and motion blur.

## 6. Recordings, Logs, and Output

### 6.1 Loop Recording

Recording directory:

```text
$STATE_ROOT/recordings/single/
```

Recording files are usually named `recD_*.mp4`. Segmented loop recording is enabled by default. Stop the model before copying recordings so that the final MP4 file is properly finalized.

```sh
find "$STATE_ROOT/recordings/single" \
  -type f -name 'recD_*.mp4' -exec ls -lh {} \;
```

### 6.2 AI Log

```text
$STATE_ROOT/logs/ai_yolo26s_det_track_416.log
```

```sh
tail -100 "$STATE_ROOT/logs/ai_yolo26s_det_track_416.log"
```

### 6.3 RTSP and Recording Log

```text
$STATE_ROOT/logs/loop_8558.log
```

```sh
tail -100 "$STATE_ROOT/logs/loop_8558.log"
```

### 6.4 AI Output

```text
$STATE_ROOT/output/
```

## 7. Stop the Model

```sh
STATE_ROOT="$STATE_ROOT" \
sh "$AI_EXAMPLES_ROOT/extensions/stop_rtsp_record_ai.sh"
```

Stop the model before copying recordings, switching models, or adjusting the video pipeline.

## 8. Copy Recordings to a Computer

The following example assumes a board IP address of `10.0.0.2`, the `root` user, and the default `STATE_ROOT`.

### 8.1 Windows PowerShell

```powershell
New-Item -ItemType Directory -Force "E:\edgeai_records\yolo26s_det_track_416"

scp `
  "root@10.0.0.2:/sdcard/mmcblk0p7/intellix-edgeai-data/recordings/single/recD_*.mp4" `
  "E:\edgeai_records\yolo26s_det_track_416\"
```

## 9. Adjustable Parameters

Common parameters include CONF_THRESHOLD (default: 0.25), TOP_K (default: 200), and TRACK_CLASS_ID (default: 0, the person class). Raising the confidence threshold can reduce false detections but may increase missed detections.

## 10. Technical Notes

The model input size is 416×416 and the video frame is 1920×1080. The detector supports letterbox preprocessing and SDK MOT tracking. Tracking IDs may change after occlusion or when an object leaves and re-enters the frame.

The model manifest currently specifies `cv75_board_tested: false`, which means that the board-validation status in the manifest has not yet been updated. Use actual validation results from the target board before release.

## 11. Troubleshooting

### 11.1 Script Reports Insufficient Permissions

Repeat the permission commands in Section 3.3 and check:

```sh
ls -l \
  "$AI_EXAMPLES_ROOT/extensions/run_rtsp_record_ai.sh" \
  "$MODEL_ROOT/run.sh"
```

### 11.2 Model File Not Found

```sh
ls -lh "$MODEL_ROOT/model/model.bin"
```

Confirm that the complete model directory has been copied to the development board.

### 11.3 Environment Preflight Check Fails

```sh
"$MODEL_ROOT/preflight.sh" live
uname -m
ls -l /dev/cavalry /dev/iav
getconf GNU_LIBC_VERSION
```

This model requires an AArch64 CV75 environment, matching board drivers, and glibc 2.38 or later.

### 11.4 VLC Cannot Connect

Confirm that the computer can reach the development board, the board IP address is correct, port 8558 is listening, and `$STATE_ROOT/logs/loop_8558.log` contains no relevant errors.

### 11.5 Video Is Present but Expected AI Results Are Missing

Confirm that the scene matches the model's intended use, the AI process is still running, logs continue to update, the Canvas ID and Stream ID are correct, and the thresholds are not set too high.

### 11.6 Recording File Cannot Be Played

Run the stop command in Section 7 to finalize the recording file before copying it.

### 11.7 Insufficient Storage Space

```sh
df -h "$STATE_ROOT"
du -sh "$STATE_ROOT"
```

Remove logs, recordings, and test output that are no longer needed.

## 12. Related Files

| File | Description |
| :--- | :--- |
| `manifest.json` | Model, input/output, and runtime-environment information |
| `config/model.env` | Model type and runtime-program configuration |
| `config/video.env` | Camera and EFM configuration |
| `run.sh` | Model runtime entry point |
| `preflight.sh` | Board-environment check |
| `prepare_video.sh` | Video-resource preparation |
| `SHA256SUMS.txt` | File-integrity verification information |

The unified video-pipeline entry point is `extensions/run_rtsp_record_ai.sh`; the status and stop scripts are `extensions/status_rtsp_record_ai.sh` and `extensions/stop_rtsp_record_ai.sh`, respectively.

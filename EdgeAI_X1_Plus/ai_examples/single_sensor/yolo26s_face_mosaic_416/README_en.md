# YOLO26s Face Detection and Mosaic

## 1. Model Description

This example uses the YOLO26s face-detection model to detect faces in a single camera feed on the EdgeAI X1 Plus development board and applies mosaic processing to detected regions through the EFM video pipeline.

This function demonstrates real-time face-region masking and must not be regarded as an absolute anonymization solution. Missed detections, occlusion, profile faces, motion blur, or video-pipeline failures may leave some faces unobscured. Thorough validation against actual business requirements is required.

## 2. Model Directory

```text
<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples/single_sensor/yolo26s_face_mosaic_416
```

This model uses a dedicated EFM pipeline. It cannot use the normal single-camera entry point `extensions/run_rtsp_record_ai.sh` and cannot run at the same time as normal OSD, dual-camera, or external-video EFM pipelines.

## 3. Prerequisites

### 3.1 Hardware and Environment Requirements

- EdgeAI X1 Plus development board;
- A correctly connected camera;
- Available `/dev/iav` and `/dev/cavalry` devices;
- A computer with network access to the board and VLC or FFmpeg installed;
- No other function currently using EFM or the video-memory partitions.

### 3.2 Set Paths

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/single_sensor/yolo26s_face_mosaic_416"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT

mkdir -p "$STATE_ROOT/logs" "$STATE_ROOT/output"
test -d "$MODEL_ROOT" && echo "model directory OK"
```

If the repository is located elsewhere, change only `REPOSITORY_ROOT`.

### 3.3 Set Execute Permissions

```sh
find "$MODEL_ROOT" -type f -name '*.sh' -exec chmod 755 {} +
find "$MODEL_ROOT/bin" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/tools" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/scripts" \
  -type f -name '*.sh' -exec chmod 755 {} +
```

## 4. Start the Model

Run from a clean startup state. If the board previously ran another video function, stop the related processes and reboot the board, then set the variables from Section 3.2 again.

First initialize the sensor configuration and 3A service already validated for the board. The following commands apply to an IMX678 + IMX662 configuration. If the actual hardware differs, use the sensor initialization parameters in the device delivery documentation instead of copying these commands directly:

```sh
init.sh --na
test_aaa_service -a &

modprobe imx678_mipi \
  vinc_id=0 addr=0x1a bus_id=3 lane=4

modprobe imx662_mipi \
  vinc_id=4 addr=0x1a bus_id=0
```

Check the service and drivers:

```sh
ps | grep '[t]est_aaa_service'
lsmod | grep -E 'imx678_mipi|imx662_mipi'
```

Run the model environment check and prepare the video resources:

```sh
"$MODEL_ROOT/preflight.sh" live
"$MODEL_ROOT/prepare_video.sh" --takeover
```

Start the face-mosaic model:

```sh
nohup "$MODEL_ROOT/run.sh" live \
  > "$STATE_ROOT/logs/ai_face_s.log" 2>&1 &

echo $! > "$STATE_ROOT/yolo26s_face_mosaic_416.pid"
```

If the model package requires `rtsp_server` to be started separately, start it through the model's existing launcher or the method provided by the board environment. Do not run normal single-camera, dual-camera, or external-video EFM functions at the same time.

## 5. View AI Results

Assuming that the board IP address is `10.0.0.2`, EFM output is normally available at:

```text
rtsp://10.0.0.2/stream2
```

### 5.1 VLC Graphical Interface

In VLC, select **Media > Open Network Stream** and enter the URL above.

### 5.2 VLC Command Line

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

The normal display should show mosaic blocks over face regions. Results are affected by face size, angle, occlusion, lighting, and motion blur.

## 6. Recordings, Logs, and Output

### 6.1 Record on the Computer

This dedicated EFM pipeline does not currently use the normal single-camera loop recording on the board. Use FFmpeg on a computer to save the RTSP output:

```powershell
ffmpeg `
  -rtsp_transport tcp `
  -i "rtsp://10.0.0.2/stream2" `
  -c copy `
  "E:\edgeai_records\yolo26s_face_mosaic_416.mp4"
```

Press `q` to stop recording so that the MP4 file is finalized correctly.

### 6.2 AI Log

```text
$STATE_ROOT/logs/ai_face_s.log
```

```sh
tail -100 "$STATE_ROOT/logs/ai_face_s.log"
```

### 6.3 AI Output

```text
$STATE_ROOT/output/
```

## 7. Stop the Model

Use the PID file first to stop the model started by this procedure:

```sh
if test -f "$STATE_ROOT/yolo26s_face_mosaic_416.pid"; then
  kill "$(cat "$STATE_ROOT/yolo26s_face_mosaic_416.pid")" 2>/dev/null || true
  rm -f "$STATE_ROOT/yolo26s_face_mosaic_416.pid"
fi
```

If the model process still exists, inspect and stop it:

```sh
ps | grep '[f]ace_mask_efm'
pkill -f face_mask_efm 2>/dev/null || true
```

Stop `rtsp_server` only when it was started exclusively for this function and no other service uses it:

```sh
pkill -f rtsp_server 2>/dev/null || true
```

## 8. Copy Recordings to a Computer

This model records with FFmpeg on the computer by default, so the file is already on that computer and does not need to be copied from the board. If output was written to the board manually, stop the writer before copying it with `scp`.

## 9. Adjustable Parameters

The face-detection threshold, mosaic region, and display effect are controlled by the model configuration and runtime scripts. Validate the defaults first, then adjust them for missed detections, false detections, and masking coverage. After each change, recheck frontal faces, profile faces, distant faces, occlusion, and motion scenes.

## 10. Technical Notes

- Video input and output are 1920×1080;
- Model input is 416×416;
- `EFM=1` in `config/video.env`, so a dedicated EFM video pipeline is used;
- The model requires glibc 2.38 or later;
- The EFM ABI recorded in the manifest still requires continuous validation in the target CV75 environment;
- The manifest currently specifies `cv75_board_tested: false`; update it from actual board test results before release;
- Mosaic covers only successfully detected faces and cannot guarantee anonymization under all conditions.

## 11. Troubleshooting

### 11.1 `ea_env_open failed` or Incorrect IAV State

This normally means that the video pipeline is not in the required state or another function still occupies IAV/EFM. Stop other video functions, reboot the board if necessary, and run `prepare_video.sh --takeover` again.

### 11.2 EFM or Video-Memory Partition Allocation Fails

Confirm that no normal single-camera, dual-camera, or external-video function is running. Reboot the board when switching between different video-memory configurations.

### 11.3 VLC Cannot Open `/stream2`

Check board networking, the `rtsp_server` process, model logs, and listening ports, and confirm that the actual board IP address is used.

### 11.4 Video Is Present but Mosaic Is Missing

Check the model process and AI log, make sure faces are clear and large enough, and confirm that the video actually comes from the EFM output stream.

### 11.5 Script Reports Insufficient Permissions

Repeat the permission commands from Section 3.3.

## 12. Related Files

| File | Description |
| :--- | :--- |
| `manifest.json` | Model, input/output, validation status, and EFM ABI information |
| `config/model.env` | Model and runtime-program configuration |
| `config/video.env` | Single-camera and EFM configuration |
| `run.sh` | Face-mosaic runtime entry point |
| `preflight.sh` | Board-environment check |
| `prepare_video.sh` | EFM video-pipeline preparation |
| `SHA256SUMS.txt` | File-integrity verification information |

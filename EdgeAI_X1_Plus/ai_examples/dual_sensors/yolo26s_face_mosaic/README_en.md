# YOLO26s Dual-Channel Face Detection and Mosaic

## 1. Model Description

This example processes two camera feeds simultaneously on the EdgeAI X1 Plus development board. A single YOLO26s face-detection process handles both cameras and adds mosaic blocks to face regions through two EFM outputs.

| Channel | Camera | Function | Canvas | Stream | RTSP URL |
| :--- | :--- | :--- | ---: | ---: | :--- |
| cam0 | IMX678 | Face detection and mosaic | 0 | 0 | `rtsp://<BOARD_IP>/stream1` |
| cam1 | IMX662 | Face detection and mosaic | 1 | 1 | `rtsp://<BOARD_IP>/stream2` |

Mosaic results are affected by face size, angle, occlusion, lighting, and motion blur and must not be regarded as an absolute anonymization guarantee.

## 2. Model Directory

```text
<repository-clone-directory>/EdgeAI_X1_Plus/ai_examples/dual_sensors/yolo26s_face_mosaic
```

This model uses a dedicated dual-channel EFM pipeline. It cannot use the normal dual-model entry point `extensions/run_dual_all.sh` and cannot run at the same time as normal single-camera, dual-camera OSD, or external-video EFM functions.

## 3. Prerequisites

### 3.1 Hardware and Environment Requirements

- EdgeAI X1 Plus development board;
- Correctly connected IMX678 and IMX662 cameras;
- Available `/dev/iav` and `/dev/cavalry` devices;
- A computer with network access to the board and VLC or FFmpeg installed;
- No other function currently using EFM or video memory.

### 3.2 Set Paths

```sh
REPOSITORY_ROOT=/sdcard/mmcblk0p7/Intellix-Robotics-EdgeAI-X-Solution
AI_EXAMPLES_ROOT="$REPOSITORY_ROOT/EdgeAI_X1_Plus/ai_examples"
MODEL_ROOT="$AI_EXAMPLES_ROOT/dual_sensors/yolo26s_face_mosaic"
STATE_ROOT=/sdcard/mmcblk0p7/intellix-edgeai-data

export REPOSITORY_ROOT AI_EXAMPLES_ROOT MODEL_ROOT STATE_ROOT
mkdir -p "$STATE_ROOT/logs" "$STATE_ROOT/output"
```

### 3.3 Set Execute Permissions

```sh
find "$MODEL_ROOT" -type f -name '*.sh' -exec chmod 755 {} +
find "$MODEL_ROOT/bin" -type f -exec chmod 755 {} +
find "$MODEL_ROOT/tools" -type f -exec chmod 755 {} +
find "$AI_EXAMPLES_ROOT/extensions/board_support/bin" -type f -exec chmod 755 {} +
```

## 4. Start the Model

Stop other video functions and reboot the board first. After logging in again, set the variables from Section 3.2 and initialize both sensors:

```sh
cd /sdcard/mmcblk0p7
init.sh --na
test_aaa_service -a &
sleep 1
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0
```

Prepare the dual-channel EFM resources and start the model:

```sh
RESOURCE_CFG="$AI_EXAMPLES_ROOT/extensions/dual_face_efm.lua" \
"$MODEL_ROOT/prepare_video.sh" --takeover

nohup env OUTPUT_DIR="$STATE_ROOT/output" \
  "$MODEL_ROOT/run_dual.sh" live \
  > "$STATE_ROOT/logs/dual_face.log" 2>&1 &

echo $! > "$STATE_ROOT/yolo26s_face_mosaic.pid"
```

If `rtsp_server` is not yet running on the board, start one instance only:

```sh
if ! ps | grep '[r]tsp_server' >/dev/null 2>&1; then
  rtsp_server &
  sleep 3
fi
```

## 5. View AI Results

```text
cam0: rtsp://10.0.0.2/stream1
cam1: rtsp://10.0.0.2/stream2
```

### 5.1 VLC Graphical Interface

In VLC, select **Media > Open Network Stream** and enter each URL.

### 5.2 VLC Command Line

```sh
vlc --rtsp-tcp "rtsp://10.0.0.2/stream1"
vlc --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

Under normal conditions, face regions in both video feeds should be covered by mosaic blocks.

## 6. Recordings, Logs, and Output

### 6.1 Record on the Computer

This dedicated EFM pipeline does not use the normal dual-model loop recording on the board. Run the following commands in two PowerShell windows on the computer:

```powershell
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream1" -c copy -t 60 "E:\edgeai_records\face_cam0.mp4"
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream2" -c copy -t 60 "E:\edgeai_records\face_cam1.mp4"
```

### 6.2 AI Log

```text
$STATE_ROOT/logs/dual_face.log
```

```sh
tail -100 "$STATE_ROOT/logs/dual_face.log"
```

### 6.3 AI Output

```text
$STATE_ROOT/output/
```

## 7. Stop the Model

```sh
if test -f "$STATE_ROOT/yolo26s_face_mosaic.pid"; then
  kill "$(cat "$STATE_ROOT/yolo26s_face_mosaic.pid")" 2>/dev/null || true
  rm -f "$STATE_ROOT/yolo26s_face_mosaic.pid"
fi

pkill -f face_mask_efm 2>/dev/null || true
```

Stop `rtsp_server` only if no other function uses it:

```sh
pkill -f rtsp_server 2>/dev/null || true
```

## 8. Copy Recordings to a Computer

This model records with FFmpeg on the computer by default, so recordings are already stored on the computer and do not need to be copied from the board.

## 9. Adjustable Parameters

The main parameters are in `config/face.ini`, including face confidence, NMS threshold, mosaic grid, and queue depth. Validate the defaults first, then adjust them for missed detections, false detections, and masking coverage.

## 10. Technical Notes

- Both video feeds are 1920×1080 and model input is 416×416;
- One process handles both cameras and maintains two EFM outputs;
- The same encoding stream cannot be used by multiple EFM feeders at the same time;
- The EFM pipeline cannot be mixed with the normal OSD video pipeline;
- Mosaic covers only successfully detected faces;
- Actual results and performance must be measured on the target board.

## 11. Troubleshooting

### 11.1 EFM or Video Memory Cannot Be Allocated

Stop other AI/EFM functions. Reboot the board if necessary, then run this procedure again.

### 11.2 No Video in VLC

Check that EFM resource preparation succeeded, `rtsp_server` is running, and the board IP address is correct.

### 11.3 Video Is Present but Mosaic Is Missing

Check whether `frames` and `faces` continue to update in `dual_face.log`, and confirm that the current stream is an EFM output stream.

### 11.4 FFmpeg Cannot Run

Confirm that FFmpeg is installed and available in `PATH`. The RTSP URL must begin with `rtsp://` and must not contain a backslash.

## 12. Related Files

| File | Description |
| :--- | :--- |
| `manifest.json` | Dual-channel face model and video-mapping information |
| `config/face.ini` | Face detection, mosaic, and dual-input configuration |
| `run_dual.sh` | Dual-channel face-model entry point |
| `prepare_video.sh` | Dual-channel EFM resource preparation |
| `extensions/dual_face_efm.lua` | Dual-channel EFM video resources |
| `SHA256SUMS.txt` | File-integrity verification information |

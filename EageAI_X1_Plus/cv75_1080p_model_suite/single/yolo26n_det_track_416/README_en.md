# yolo26n_det_track_416 YOLO26n lightweight object detection and person tracking

## 1 Overview

- Function: YOLO26n lightweight object detection and person tracking
- Video input: 1920×1080
- Model input: 416×416
- Canvas: 1
- Stream: 1
- RTSP: `rtsp://10.0.0.2:8559/detn`

Detects 80 COCO classes and tracks the person class by default. The lightweight model prioritizes speed and lower resource use.

## 2 Deployment and first-time permissions

Extract the complete suite to `/sdcard/mmcblk0p7/suite_test`. Verify the model directory first:

```sh
ssh root@10.0.0.2
ls -ld /sdcard/mmcblk0p7/suite_test/single/yolo26n_det_track_416
```

After the first extraction or after replacing files, run:

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
chmod +x single/yolo26n_det_track_416/run.sh
chmod +x single/yolo26n_det_track_416/prepare_video.sh
chmod +x single/yolo26n_det_track_416/preflight.sh
chmod +x single/yolo26n_det_track_416/bin/* single/yolo26n_det_track_416/tools/*
```

## 3 Start

Reboot first when switching from a dual-lane or face case:

```sh
sync && reboot
```

Reconnect and run:

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/run_rtsp_record_ai.sh yolo26n_det_track_416 1 1 8559 /detn
```

This starts the video chain, AI application, RTSP streaming and loop recording.

## 4 View the result

Method 1: start VLC from Windows Command Prompt:

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2:8559/detn"
```

Method 2: in VLC, select **Media > Open Network Stream** and enter:

```text
rtsp://10.0.0.2:8559/detn
```

Expected result: object boxes and person tracking IDs from the lightweight model.

## 5 Recording, stop and export

The board keeps up to five 5-second recordings and overwrites the oldest file:

```text
/sdcard/mmcblk0p7/suite_test/recD_000000NN.mp4
```

Stop before copying so the final MP4 trailer is written:

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/stop_rtsp_record_ai.sh
```

Export from Windows:

```cmd
mkdir records\single
scp root@10.0.0.2:/sdcard/mmcblk0p7/suite_test/recD_*.mp4 records\single\
vlc.exe records\single\recD_00000001.mp4
```

## 6 Technical notes

- Ordinary single-lane cases use the existing 1080p canvas and do not use the EFM path.
- Encoder FPS is not the same as measured AI inference FPS.
- Lighting, distance, occlusion and motion blur affect model results.
- Measure actual speed and resource use on the target board.

## 7 Logs and output

- AI log: `/sdcard/mmcblk0p7/suite_test/logs/ai_yolo26n_det_track_416.log`
- RTSP/recording log: `/sdcard/mmcblk0p7/suite_test/logs/loop_8559.log`
- AI output: `/sdcard/mmcblk0p7/suite_test/ai_out/`

## 8 Troubleshooting

- `[MISS]`: verify the file and restore execute permissions.
- VLC cannot connect: verify network access to 10.0.0.2 and inspect the startup logs.
- Video without AI results: inspect the AI log, Canvas/Stream mapping and scene content.
- MP4 cannot play: stop recording before copying the file.

## 9 Related files

- `board_support/scripts/cv75_run_2_vin_imx678_imx662.sh`: video startup script.
- `board_support/bin/test-venccap-rtsp-loop-record`: RTSP and loop-recording program.

For board connection, networking and SSH login, see Chapters 2 and 3 of the iOnevision X1 Plus Quick Start Guide.

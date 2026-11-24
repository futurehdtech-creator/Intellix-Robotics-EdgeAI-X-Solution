# depth_anything_vits14_224 Depth Anything monocular relative depth estimation

## 1 Overview

- Function: Depth Anything monocular relative depth estimation
- Video input: 1920×1080
- Model input: 224×224
- Canvas: 1
- Stream: 1
- RTSP: `rtsp://10.0.0.2:8563/depth`

Outputs relative depth, not metric distance. Metric ranging requires calibration and scale recovery.

## 2 Deployment and first-time permissions

Extract the complete suite to `/sdcard/mmcblk0p7/suite_test`. Verify the model directory first:

```sh
ssh root@10.0.0.2
ls -ld /sdcard/mmcblk0p7/suite_test/single/depth_anything_vits14_224
```

After the first extraction or after replacing files, run:

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
chmod +x single/depth_anything_vits14_224/run.sh
chmod +x single/depth_anything_vits14_224/prepare_video.sh
chmod +x single/depth_anything_vits14_224/preflight.sh
chmod +x single/depth_anything_vits14_224/bin/* single/depth_anything_vits14_224/tools/*
```

## 3 Start

Reboot first when switching from a dual-lane or face case:

```sh
sync && reboot
```

Reconnect and run:

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/run_rtsp_record_ai.sh depth_anything_vits14_224 1 1 8563 /depth
```

This starts the video chain, AI application, RTSP streaming and loop recording.

## 4 View the result

Method 1: start VLC from Windows Command Prompt:

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2:8563/depth"
```

Method 2: in VLC, select **Media > Open Network Stream** and enter:

```text
rtsp://10.0.0.2:8563/depth
```

Expected result: a grayscale or pseudo-color relative depth map.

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

- AI log: `/sdcard/mmcblk0p7/suite_test/logs/ai_depth_anything_vits14_224.log`
- RTSP/recording log: `/sdcard/mmcblk0p7/suite_test/logs/loop_8563.log`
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

# dual_yolo26n_det Dual YOLO26n lightweight object detection and tracking

## 1 Overview

| Lane | Sensor | Model | Canvas | Stream | RTSP |
|---|---|---|---:|---:|---|
| cam0 / lane0 | IMX678 | YOLO26n detection and tracking | 0 | 0 | `rtsp://10.0.0.2:8560/cam0` |
| cam1 / lane1 | IMX662 | YOLO26n detection and tracking | 1 | 1 | `rtsp://10.0.0.2:8561/cam1` |

The lanes use two independent sensors. This is neither duplicate inference on one frame nor network batch=2.

## 2 Deployment and first-time permissions

Extract the complete suite to `/sdcard/mmcblk0p7/suite_test`. Verify the model directory first:

```sh
ssh root@10.0.0.2
ls -ld /sdcard/mmcblk0p7/suite_test/dual/dual_yolo26n_det
```

After first extraction or replacing files, run:

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
chmod +x dual/dual_yolo26n_det/run_dual.sh dual/dual_yolo26n_det/prepare_video.sh dual/dual_yolo26n_det/preflight.sh
chmod +x dual/dual_yolo26n_det/lane0/run.sh dual/dual_yolo26n_det/lane1/run.sh
chmod +x dual/dual_yolo26n_det/lane0/preflight.sh dual/dual_yolo26n_det/lane1/preflight.sh
chmod +x dual/dual_yolo26n_det/lane0/bin/* dual/dual_yolo26n_det/lane1/bin/*
```

## 3 Start

Reboot before starting a dual-lane case:

```sh
sync && reboot
```

Reconnect and run:

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/run_dual_all.sh dual_yolo26n_det 8560 8561
```

This starts dual video, two AI lanes, two RTSP streams and loop recording.

## 4 View the results

Method 1: start both VLC sessions from Windows Command Prompt:

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2:8560/cam0"
vlc.exe --rtsp-tcp "rtsp://10.0.0.2:8561/cam1"
```

Method 2: in VLC, select **Media > Open Network Stream** and open the two RTSP URLs above.

- cam0: boxes and tracking IDs.
- cam1: boxes and tracking IDs.

## 5 Loop recording

Recording directory: `/sdcard/mmcblk0p7/suite_test/recDual/`

| Lane | File name | Segment duration | Maximum files |
|---|---|---:|---:|
| cam0 | `c0_000000NN.mp4` | 10 seconds | 6 |
| cam1 | `c1_000000NN.mp4` | 10 seconds | 6 |

The two lanes keep up to 12 files in total and overwrite their own oldest files. Starting `run_dual_all.sh` again removes old recordings, so export files first.

## 6 Stop and export

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/stop_dual_all.sh
```

Wait about three seconds, then export from Windows:

```cmd
mkdir records\dual
scp root@10.0.0.2:/sdcard/mmcblk0p7/suite_test/recDual/*.mp4 records\dual\
vlc.exe records\dual\c0_00000001.mp4
vlc.exe records\dual\c1_00000001.mp4
```

## 7 Dual-lane technical notes

- Both models share VP, DDR and CPU resources; two 30-FPS AI rates are not guaranteed.
- Separate OSD offsets prevent results from appearing on the other stream.
- Tracking IDs are lane-local; cross-camera ReID is not provided.
- Do not run the lane-local `prepare_video.sh` scripts because one may replace the other video resource.
- Use `extensions/run_dual_all.sh` for customer functional testing.

## 8 Logs and output

- Logs: `/sdcard/mmcblk0p7/suite_test/logs/dual_dual_yolo26n_det/`
- Recordings: `/sdcard/mmcblk0p7/suite_test/recDual/`
- AI output: `/sdcard/mmcblk0p7/suite_test/ai_out/`

## 9 Troubleshooting

- `[MISS] lane0/run.sh` or `lane1/run.sh`: verify that the complete package was extracted directly as `suite_test` and that both files exist.
- VLC cannot connect: check PC networking, venccap processes and the selected ports.
- Only one lane appears: stop, reboot the board and start the dual case again.
- MP4 cannot play: stop recording before copying files.

## 10 Related files

- `extensions/dual_1080p_v4.lua`: dual 1080p video resource.
- `board_support/bin/test-venccap-rtsp-loop-record-multilane`: dual RTSP and loop-recording program.

For board connection, networking and SSH login, see Chapters 2 and 3 of the iOnevision X1 Plus Quick Start Guide.

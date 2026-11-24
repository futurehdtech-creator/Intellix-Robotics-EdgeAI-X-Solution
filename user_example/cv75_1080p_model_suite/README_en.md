# CV75 1080p Model Function Test Suite

## 1 Purpose

This suite tests single- and dual-lane AI models on the iOnevision X1 Plus CV75 board. It includes models, launch scripts, video resources, RTSP/recording programs and reference source code.

- Board IP: `10.0.0.2`
- Login: `root`, empty password
- Sensors: IMX678 (4K) and IMX662 (1080p)
- Fixed deployment directory: `/sdcard/mmcblk0p7/suite_test`

The suite contains prebuilt applications. PC-side development SDK installation is not required for functional testing. Use the separately delivered iOnevision X1 Plus Application Development SDK for rebuilding or customization.

## 2 Directories

| Directory | Description |
|---|---|
| `single/` | Eight single-lane models |
| `dual/` | Seven dual-lane cases |
| `extensions/` | Launch, stop, status, RTSP and recording orchestration |
| `board_support/` | Board video scripts, Lua resources, RTSP/recording programs and source |
| `build_reference/` | Build reference material |

## 3 Deployment

Extraction must directly create:

```text
/sdcard/mmcblk0p7/suite_test/README_zh.md
/sdcard/mmcblk0p7/suite_test/README_en.md
/sdcard/mmcblk0p7/suite_test/single/
/sdcard/mmcblk0p7/suite_test/dual/
/sdcard/mmcblk0p7/suite_test/extensions/
/sdcard/mmcblk0p7/suite_test/board_support/
```

After first extraction or replacing files:

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
find single dual -type f -name "*.sh" -exec chmod +x {} \;
```

## 4 Model index

### 4.1 Single lane

| Model | Function | RTSP |
|---|---|---|
| `yolo26s_det_track_416` | YOLO26s object detection and person tracking | `rtsp://10.0.0.2:8558/det` |
| `yolo26n_det_track_416` | YOLO26n lightweight object detection and person tracking | `rtsp://10.0.0.2:8559/detn` |
| `yolo26s_pose_416` | YOLO26s human pose estimation | `rtsp://10.0.0.2:8560/pose` |
| `yolo26n_pose_416` | YOLO26n lightweight human pose estimation | `rtsp://10.0.0.2:8561/posen` |
| `yolo26s_seg_416` | YOLO26s instance segmentation | `rtsp://10.0.0.2:8562/seg` |
| `depth_anything_vits14_224` | Depth Anything monocular relative depth estimation | `rtsp://10.0.0.2:8563/depth` |
| `yolo26s_face_mosaic_416` | YOLO26s face detection and mosaic | `rtsp://10.0.0.2/stream2` |
| `yolov8n_face_mosaic_416` | YOLOv8n-Face detection and mosaic | `rtsp://10.0.0.2/stream2` |

### 4.2 Dual lane

| Model | Function | RTSP |
|---|---|---|
| `dual_yolo26s_det` | Dual YOLO26s object detection and tracking | `8558/cam0`, `8559/cam1` |
| `dual_yolo26n_det` | Dual YOLO26n lightweight object detection and tracking | `8560/cam0`, `8561/cam1` |
| `dual_yolo26s_pose` | Dual YOLO26s human pose estimation | `8560/cam0`, `8561/cam1` |
| `yolo26s_det_pose` | Dual object detection and human pose | `8560/cam0`, `8561/cam1` |
| `yolo26s_det_seg` | Dual object detection and instance segmentation | `8560/cam0`, `8561/cam1` |
| `yolo26s_det_depth` | Dual object detection and relative depth | `8560/cam0`, `8561/cam1` |
| `dual_yolo26s_face_mosaic` | Dual YOLO26s face mosaic | `/stream1`, `/stream2` |

## 5 Test workflow

1. Extract the complete package to `/sdcard/mmcblk0p7/suite_test`.
2. Set execute permissions.
3. Select a model and read its top-level `README_en.md`; Chinese users can use `README_zh.md`.
4. Use `extensions/run_rtsp_record_ai.sh` for ordinary single-lane models.
5. Reboot and use `extensions/run_dual_all.sh` for ordinary dual-lane cases.
6. Follow the dedicated EFM procedure for face cases.
7. View results in VLC, then stop and export recordings as documented.

## 6 Recording

- Ordinary single lane: five 5-second files named `recD_*.mp4`.
- Ordinary dual lane: six 10-second files per lane, up to 12 files in `recDual/`.
- EFM face: record on the PC with FFmpeg. Install FFmpeg on Windows before first use; see the selected face model README.

Stop recording before copying board-side MP4 files.

## 7 Technical boundaries

- Video canvases are 1920×1080; model input size is separate from video resolution.
- Ordinary video and EFM face paths cannot be mixed.
- Dual cases share VP, DDR and CPU resources; 30-FPS video does not imply 30-FPS AI inference.
- Depth Anything produces relative, not metric, depth.
- Tracking IDs are lane-local; cross-camera ReID is not provided.

## 8 Troubleshooting

- `[MISS]`: verify paths and restore execute permissions.
- VLC cannot connect: check networking, processes, ports and model logs.
- Only one dual lane appears: stop, reboot and restart the dual case.
- MP4 cannot play: stop recording before copying files.

## 9 Documentation

- Root `README_zh.md` / `README_en.md`: suite overview and overall test workflow.
- Model-level `README_zh.md` / `README_en.md`: complete procedure for the selected model.
- Model-level `README_zh.md` / `README_en.md`: complete Chinese and English guides.

For board connection, networking and SSH login, see Chapters 2 and 3 of the iOnevision X1 Plus Quick Start Guide.

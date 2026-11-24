# CV75 1080p模型功能测试套件

## 1 套件用途

本套件用于在iOnevision X1 Plus（CV75）板卡上测试单路和双路AI模型，包含模型、运行脚本、视频资源、RTSP/录像程序和参考源码。

- 板卡IP：`10.0.0.2`
- 登录：`root`，空密码
- Sensor：IMX678（4K）和IMX662（1080p）
- 固定部署目录：`/sdcard/mmcblk0p7/suite_test`

本套件是预编译运行包，模型功能测试不需要在PC安装开发SDK。二次开发使用单独交付的iOnevision X1 Plus应用开发SDK。

## 2 目录

| 目录                 | 说明                      |
| ------------------ | ----------------------- |
| `single/`          | 8个单路模型                  |
| `dual/`            | 7个双路模型                  |
| `extensions/`      | 启动、停止、状态、RTSP和录像编排脚本    |
| `board_support/`   | 板端视频脚本、Lua、RTSP/录像程序及源码 |
| `build_reference/` | 编译参考资料                  |

## 3 整包部署

解压后应直接得到：

```text
/sdcard/mmcblk0p7/suite_test/README_zh.md
/sdcard/mmcblk0p7/suite_test/README_en.md
/sdcard/mmcblk0p7/suite_test/single/
/sdcard/mmcblk0p7/suite_test/dual/
/sdcard/mmcblk0p7/suite_test/extensions/
/sdcard/mmcblk0p7/suite_test/board_support/
```

首次解压或覆盖文件后设置权限：

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
find single dual -type f -name "*.sh" -exec chmod +x {} \;
```

## 4 模型索引

### 4.1 单路

| 模型                          | 功能                     | RTSP                         |
| --------------------------- | ---------------------- | ---------------------------- |
| `yolo26s_det_track_416`     | YOLO26s目标检测与人物跟踪       | `rtsp://10.0.0.2:8558/det`   |
| `yolo26n_det_track_416`     | YOLO26n轻量目标检测与人物跟踪     | `rtsp://10.0.0.2:8559/detn`  |
| `yolo26s_pose_416`          | YOLO26s人体姿态估计          | `rtsp://10.0.0.2:8560/pose`  |
| `yolo26n_pose_416`          | YOLO26n轻量人体姿态估计        | `rtsp://10.0.0.2:8561/posen` |
| `yolo26s_seg_416`           | YOLO26s实例分割            | `rtsp://10.0.0.2:8562/seg`   |
| `depth_anything_vits14_224` | Depth Anything单目相对深度估计 | `rtsp://10.0.0.2:8563/depth` |
| `yolo26s_face_mosaic_416`   | YOLO26s人脸检测与马赛克        | `rtsp://10.0.0.2/stream2`    |
| `yolov8n_face_mosaic_416`   | YOLOv8n-Face人脸检测与马赛克   | `rtsp://10.0.0.2/stream2`    |

### 4.2 双路

| 模型                         | 功能                 | RTSP                    |
| -------------------------- | ------------------ | ----------------------- |
| `dual_yolo26s_det`         | 双路YOLO26s目标检测与跟踪   | `8558/cam0`、`8559/cam1` |
| `dual_yolo26n_det`         | 双路YOLO26n轻量目标检测与跟踪 | `8560/cam0`、`8561/cam1` |
| `dual_yolo26s_pose`        | 双路YOLO26s人体姿态估计    | `8560/cam0`、`8561/cam1` |
| `yolo26s_det_pose`         | 双路目标检测与人体姿态        | `8560/cam0`、`8561/cam1` |
| `yolo26s_det_seg`          | 双路目标检测与实例分割        | `8560/cam0`、`8561/cam1` |
| `yolo26s_det_depth`        | 双路目标检测与相对深度        | `8560/cam0`、`8561/cam1` |
| `dual_yolo26s_face_mosaic` | 双路YOLO26s人脸马赛克     | `/stream1`、`/stream2`   |

## 5 测试流程

1. 将整包解压到 `/sdcard/mmcblk0p7/suite_test`。
2. 设置执行权限。
3. 选择模型并阅读其顶层 `README_zh.md`；英文用户阅读 `README_en.md`。比如"`/sdcard/mmcblk0p7/suite_test/single/yolo26n_det_track_416/README_zh.md"`
4. 普通单路使用 `extensions/run_rtsp_record_ai.sh`。
5. 普通双路重启板卡后使用 `extensions/run_dual_all.sh`。
6. face模型按照各自README执行专用EFM流程。
7. 使用VLC查看结果，按README停止并导出录像。

## 6 录像规则

- 普通单路：5秒一段，最多5段，文件为 `recD_*.mp4`。
- 普通双路：每路10秒一段，每路最多6段，合计最多12个文件，目录为 `recDual/`。
- EFM face：使用PC端FFmpeg录制；Windows首次使用前需安装FFmpeg，具体步骤见对应face模型README。

复制板端MP4前必须先停止录像，使最后一段文件正常写入。

## 7 技术边界

- 视频画布为1920×1080，模型输入尺寸不等于视频分辨率。
- 普通视频链路与EFM face链路不能混用。
- 双路模型共享VP、DDR和CPU资源，视频30 FPS不等于AI推理30 FPS。
- Depth Anything输出相对深度，不是米制距离。
- 跟踪ID仅在单路内有效，不提供跨摄像头ReID。

## 8 常见问题

- `[MISS]`：检查文件路径并重新设置执行权限。
- VLC无法连接：检查网络、进程、端口和对应模型日志。
- 双路只有一路：停止后重启板卡，再重新运行双路案例。
- MP4无法播放：复制前先执行停止命令。

## 9 文档

- 根目录 `README_zh.md` / `README_en.md`：套件总览和整体测试流程。
- 模型顶层 `README_zh.md` / `README_en.md`：对应模型的完整操作流程。
- 模型顶层 `README_zh.md` / `README_en.md`：中英文完整说明。

板卡连接、网络和SSH登录可参考《iOnevision_X1_Plus快速使用手册》第2章和第3章。

# yolo26s_det_depth 双路目标检测与相对深度

## 1 模型说明

| 通道 | Sensor | 模型 | Canvas | Stream | RTSP |
|---|---|---|---:|---:|---|
| cam0 / lane0 | IMX678 | YOLO26s检测与跟踪 | 0 | 0 | `rtsp://10.0.0.2:8560/cam0` |
| cam1 / lane1 | IMX662 | Depth Anything相对深度 | 1 | 1 | `rtsp://10.0.0.2:8561/cam1` |

两路来自两个独立Sensor，不是同一帧重复推理，也不是网络的batch=2。

## 2 部署和首次权限设置

整个套件应解压到 `/sdcard/mmcblk0p7/suite_test`。先确认模型目录存在：

```sh
ssh root@10.0.0.2
ls -ld /sdcard/mmcblk0p7/suite_test/dual/yolo26s_det_depth
```

首次解压或覆盖文件后执行：

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
chmod +x dual/yolo26s_det_depth/run_dual.sh dual/yolo26s_det_depth/prepare_video.sh dual/yolo26s_det_depth/preflight.sh
chmod +x dual/yolo26s_det_depth/lane0/run.sh dual/yolo26s_det_depth/lane1/run.sh
chmod +x dual/yolo26s_det_depth/lane0/preflight.sh dual/yolo26s_det_depth/lane1/preflight.sh
chmod +x dual/yolo26s_det_depth/lane0/bin/* dual/yolo26s_det_depth/lane1/bin/*
```

## 3 启动

双路启动前必须重启板卡：

```sh
sync && reboot
```

重新登录后执行：

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/run_dual_all.sh yolo26s_det_depth 8560 8561
```

该命令启动双路视频、两路AI、两路RTSP推流和循环录像。

## 4 查看结果

方式一：在Windows命令行分别启动VLC：

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2:8560/cam0"
vlc.exe --rtsp-tcp "rtsp://10.0.0.2:8561/cam1"
```

方式二：在VLC中选择“媒体 → 打开网络串流”，分别输入上述两个RTSP地址。

- cam0预期：检测框和跟踪ID。
- cam1预期：相对深度图。

## 5 循环录像

录像目录：`/sdcard/mmcblk0p7/suite_test/recDual/`

| 通道 | 文件名 | 每段时长 | 最大文件数 |
|---|---|---:|---:|
| cam0 | `c0_000000NN.mp4` | 10秒 | 6 |
| cam1 | `c1_000000NN.mp4` | 10秒 | 6 |

两路合计最多12个文件，各路分别覆盖本路最早的录像。再次运行 `run_dual_all.sh` 会清除旧录像，应先导出需要保留的文件。

## 6 停止和导出

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/stop_dual_all.sh
```

等待约3秒后在Windows导出：

```cmd
mkdir records\dual
scp root@10.0.0.2:/sdcard/mmcblk0p7/suite_test/recDual/*.mp4 records\dual\
vlc.exe records\dual\c0_00000001.mp4
vlc.exe records\dual\c1_00000001.mp4
```

## 7 双路技术说明

- 普通双路模型共享VP、DDR和CPU资源，不保证两路AI都达到30 FPS。
- 两路OSD使用独立偏移，避免结果串到另一画面。
- 检测/跟踪ID仅在本路有效，不提供跨摄像头ReID。
- 不要分别执行lane0、lane1内的 `prepare_video.sh`，否则可能覆盖另一条视频链路。
- 客户功能测试应使用 `extensions/run_dual_all.sh`。

## 8 日志和输出

- 双路日志：`/sdcard/mmcblk0p7/suite_test/logs/dual_yolo26s_det_depth/`
- 录像：`/sdcard/mmcblk0p7/suite_test/recDual/`
- AI输出：`/sdcard/mmcblk0p7/suite_test/ai_out/`

## 9 常见问题

- `[MISS] lane0/run.sh` 或 `lane1/run.sh`：检查整包是否直接解压为 `suite_test`，并确认对应文件存在。
- VLC无法连接：检查PC网络、venccap进程和对应端口。
- 只有一路画面：停止后重启板卡，再重新运行双路启动命令。
- MP4无法播放：复制前必须先执行停止命令。

## 10 相关文件和文档

- `extensions/dual_1080p_v4.lua`：双路1080p视频资源。
- `board_support/bin/test-venccap-rtsp-loop-record-multilane`：双路RTSP和循环录像程序。

板卡连接、网络和SSH登录可参考《iOnevision_X1_Plus快速使用手册》第2章和第3章。

# depth_anything_vits14_224 Depth Anything单目相对深度估计

## 1 模型说明

- 功能：Depth Anything单目相对深度估计
- 视频输入：1920×1080
- 模型输入：224×224
- Canvas：1
- Stream：1
- RTSP：`rtsp://10.0.0.2:8563/depth`

输出相对深度而非米制距离；实际测距需要标定和尺度恢复。

## 2 部署和首次权限设置

整个套件应解压到 `/sdcard/mmcblk0p7/suite_test`。先确认模型目录存在：

```sh
ssh root@10.0.0.2
ls -ld /sdcard/mmcblk0p7/suite_test/single/depth_anything_vits14_224
```

首次解压或覆盖文件后执行：

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
chmod +x single/depth_anything_vits14_224/run.sh
chmod +x single/depth_anything_vits14_224/prepare_video.sh
chmod +x single/depth_anything_vits14_224/preflight.sh
chmod +x single/depth_anything_vits14_224/bin/* single/depth_anything_vits14_224/tools/*
```

## 3 启动

建议切换模型或运行过双路、face模型后先重启板卡：

```sh
sync && reboot
```

重新登录后执行：

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/run_rtsp_record_ai.sh depth_anything_vits14_224 1 1 8563 /depth
```

该命令启动视频链路、AI、RTSP推流和循环录像。

## 4 查看结果

方式一：在Windows命令行启动VLC：

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2:8563/depth"
```

方式二：在VLC中选择“媒体 → 打开网络串流”，输入：

```text
rtsp://10.0.0.2:8563/depth
```

预期：显示灰度或伪彩色相对深度图。

## 5 录像、停止和导出

板端最多保留5段录像，每段5秒，满后覆盖最早的一段：

```text
/sdcard/mmcblk0p7/suite_test/recD_000000NN.mp4
```

复制录像前先停止，使最后一段MP4完成写入：

```sh
sh /sdcard/mmcblk0p7/suite_test/extensions/stop_rtsp_record_ai.sh
```

Windows导出：

```cmd
mkdir records\single
scp root@10.0.0.2:/sdcard/mmcblk0p7/suite_test/recD_*.mp4 records\single\
vlc.exe records\single\recD_00000001.mp4
```

## 6 技术说明

- 普通单路模型使用现有1080p视频画布，不使用EFM链路。
- 视频输出帧率不等于AI实际推理帧率。
- 模型效果会受到光照、距离、遮挡和运动模糊影响。
- 实际速度和资源占用以目标板测试结果为准。

## 7 日志和输出

- AI日志：`/sdcard/mmcblk0p7/suite_test/logs/ai_depth_anything_vits14_224.log`
- RTSP/录像日志：`/sdcard/mmcblk0p7/suite_test/logs/loop_8563.log`
- AI输出：`/sdcard/mmcblk0p7/suite_test/ai_out/`

## 8 常见问题

- 出现 `[MISS]`：检查文件是否存在并重新设置执行权限。
- VLC无法连接：确认PC能访问10.0.0.2，并检查启动日志。
- 有画面但没有模型结果：检查AI日志、Canvas/Stream和目标是否在画面内。
- MP4无法播放：复制前必须先执行停止命令。

## 9 相关文件和文档

- `board_support/scripts/cv75_run_2_vin_imx678_imx662.sh`：视频启动脚本。
- `board_support/bin/test-venccap-rtsp-loop-record`：RTSP推流和循环录像程序。

板卡连接、网络和SSH登录可参考《iOnevision_X1_Plus快速使用手册》第2章和第3章。

# dual_yolo26s_face_mosaic 双路YOLO26s人脸马赛克

## 1 模型说明

本模型检测人脸，在NV12图像上添加马赛克，并通过EFM重新编码。两个Sensor由一个双路进程处理。

face模型使用专用EFM流程，不能使用普通的 `run_rtsp_record_ai.sh` 或 `run_dual_all.sh`。

## 2 部署和首次权限设置

整个套件应解压到 `/sdcard/mmcblk0p7/suite_test`。先确认模型目录存在：

```sh
ssh root@10.0.0.2
ls -ld /sdcard/mmcblk0p7/suite_test/dual/dual_yolo26s_face_mosaic
```

首次解压或覆盖文件后执行：

```sh
cd /sdcard/mmcblk0p7/suite_test
chmod +x extensions/*.sh
chmod +x board_support/bin/* board_support/scripts/*.sh
find dual/dual_yolo26s_face_mosaic -type f -name "*.sh" -exec chmod +x {} \;
chmod +x dual/dual_yolo26s_face_mosaic/bin/*
```

## 3 初始化和启动

以下步骤必须按顺序执行。先在板端重启：

```sh
sync && reboot
```

等待板卡启动完成后，从PC重新登录：

```sh
ssh root@10.0.0.2
```

初始化两个Sensor：

```sh
cd /sdcard/mmcblk0p7
init.sh --na
test_aaa_service -a &
sleep 1
modprobe imx678_mipi vinc_id=0 addr=0x1a bus_id=3 lane=4
modprobe imx662_mipi vinc_id=4 addr=0x1a bus_id=0
```

分配64 MB OVERLAY和32 MB USR内存，并检查分区：

```sh
test_encode --idle --nopreview
sleep 1
test_mempart -m 4 -f ; test_mempart -m 4 -s 0x04000000 -S
test_mempart -m 2 -s 0x02000000
grep -E "IAV_PART_(OVERLAY|USR)" /proc/ambarella/cma
```

预期：OVERLAY为65536 KB，USR为32768 KB。

接管EFM资源并启动应用：

```sh
cd /sdcard/mmcblk0p7/suite_test/dual/dual_yolo26s_face_mosaic
RESOURCE_CFG=/sdcard/mmcblk0p7/suite_test/extensions/dual_face_efm.lua ./prepare_video.sh --takeover
nohup env OUTPUT_DIR=/sdcard/mmcblk0p7/suite_test/ai_out ./run_dual.sh live > /sdcard/mmcblk0p7/suite_test/logs/dual_face.log 2>&1 &
sleep 20
grep -E "SOURCE|LIVE" /sdcard/mmcblk0p7/suite_test/logs/dual_face.log | tail -8
```

预期：efm stream=0/1 visible=1920x1080；SOURCE显示manual_feed=1；LIVE中的frames递增并显示faces数量。

随后启动板端RTSP服务：

```sh
rtsp_server &
sleep 3
```

## 4 查看结果

方式一：在Windows命令行启动VLC：

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2/stream1"
```

```cmd
vlc.exe --rtsp-tcp "rtsp://10.0.0.2/stream2"
```

方式二：在VLC中选择“媒体 → 打开网络串流”，输入上述RTSP地址。

预期结果：画面正常，人脸区域显示马赛克。

## 5 Windows端准备：安装FFmpeg（仅首次执行）

EFM face模型使用Windows PC上的FFmpeg录制RTSP视频。如果执行 `ffmpeg` 时提示“无法将ffmpeg识别为cmdlet或可运行程序”，说明FFmpeg尚未安装或未加入系统PATH。

在Windows PowerShell中执行：

```powershell
winget install --id Gyan.FFmpeg --exact
```

安装完成后，关闭当前PowerShell窗口并重新打开，然后检查：

```powershell
ffmpeg -version
```

能够显示版本信息即表示安装成功。如果电脑没有 `winget`，可通过 [FFmpeg官方下载页面](https://ffmpeg.org/download.html) 获取Windows预编译版本；解压后将包含 `ffmpeg.exe` 的 `bin` 目录加入系统PATH，或者使用 `ffmpeg.exe` 的完整路径执行。

> FFmpeg只需要在Windows PC上安装一次，不需要安装到CV75板卡。

## 6 录像

开始录像前，应先确认VLC能够正常打开对应RTSP流。先创建录像目录：

```powershell
New-Item -ItemType Directory -Force "F:\ionevision\records"
```

```powershell
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream1" -c copy -t 60 "F:\ionevision\records\face_dual_cam0.mp4"
```

```powershell
ffmpeg -rtsp_transport tcp -i "rtsp://10.0.0.2/stream2" -c copy -t 60 "F:\ionevision\records\face_dual_cam1.mp4"
```

- RTSP地址应写成 `rtsp://`，不要写成 `rtsp\://`。
- 输出文件名后面不要添加反斜杠。
- `-t 60` 表示录制60秒，可根据需要修改。
- `-c copy` 表示直接保存RTSP编码数据，不在PC上重新编码。
- 如需同时录制两路，请打开两个PowerShell窗口分别执行两条命令。

## 7 停止

```sh
pkill -9 -f face_mask
pkill -9 -f rtsp_server
```

## 8 技术说明

- EFM链路修改并重新编码处理后的图像，不能与普通OSD视频链路混用。
- 同一编码stream不能同时由多个EFM feeder占用。
- 马赛克效果会受到人脸大小、角度、遮挡、运动模糊和光照影响。
- 马赛克不能被描述为绝对或不可逆的匿名化保证。

## 9 常见问题

- 无画面：检查EFM资源接管是否成功、rtsp_server是否运行。
- 有画面但无马赛克：检查face日志中的frames和faces是否递增。
- 资源分配失败：确认已停止旧AI/EFM进程，并按本文档重新启动板卡。

## 10 相关文件和文档

- `extensions/dual_face_efm.lua`：双路EFM视频资源。
- `rtsp_server`：板卡系统提供的RTSP服务。

板卡连接、网络和SSH登录可参考《iOnevision_X1_Plus快速使用手册》第2章和第3章。

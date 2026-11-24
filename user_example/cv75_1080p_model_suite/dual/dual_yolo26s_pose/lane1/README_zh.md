# yolo26s_pose_416：CV75 单路1080p上板包

本包包含CV75模型、AArch64程序、私有runtime、校准样例、资源模板和校验文件；不引用包外工程。视频输入/输出均为1920×1080@30；模型输入为416×416，不是把模型改成1080p。

状态：已编译，主机静态检查；**尚未在CV75实板验证**，不承诺实际AI帧率或精度。要求Cooper DSPv6兼容的NNctrl/VPROC/IAV、glibc≥2.38。不能用于CV7 ARCH12/CV72。不要覆盖系统libc或驱动运行库。

## 板端执行

```sh
./run.sh check
./run.sh raw /tmp/yolo26s_pose_416_raw
# 先使用该板原有脚本启动1080p摄像头，确认IAV为PREVIEW/ENCODING
./run.sh probe
CANVAS_ID=0 STREAM_ID=0 DISPLAY=1 ./run.sh live
```

stream0通常通过 `rtsp://BOARD_IP/stream1` 查看，具体以板端rtsp_server映射为准。Ctrl+C停止应用，不停止已有摄像头或编码服务。测试前不要同时启动其他案例占用同一stream/OSD/EFM。

## 视频资源

默认仅attach，不切换传感器、不修改GPIO、不停止其他进程。若原板1080p资源已经合适，不用takeover。
如需本包配置，先停止已有AI/EFM应用并确认 `resources/video.lua` 中vsrc0和1080p模式匹配实际传感器，再明确执行：

```sh
sudo ./prepare_video.sh --takeover
./run.sh live
```

该命令会停止现有编码/预览；不会加载传感器/桥接驱动或启动AAA。按CV75板卡厂商脚本先初始化这些设备。资源模板还需目标板验证；preview失败时脚本立即退出，不继续查询canvas。

OSD包预留64MiB overlay，单路offset=0；仅支持本批1080p模板，不可直接用于8K。低延迟视频编码与AI频率是不同指标。

## 输出与验收

推理输出/日志默认放/tmp，不保存本地视频。先raw验证模型架构，再检查canvas/stream一一对应、检测框位置、实际帧率、CPU/DDR和长稳。SDK/模型许可条款见总包LICENSE_NOTES.md。

姿态含17个COCO关键点和人物MOT。预处理保持原实时程序的RGB直接resize，非letterbox；不能将它与检测包letterbox输入混称同一预处理。DISPLAY=0可关闭OSD。MAX_FRAMES仅raw/det/SDK应用生效；此pose实时程序持续运行到Ctrl+C。

```
# iOnevision X1 Plus 应用开发SDK说明

本目录提供iOnevision X1 Plus应用程序开发所需的交叉编译工具链、AI应用示例和视频应用示例。用户可以在x86_64 Linux系统中编译程序，再将生成的AArch64程序复制到iOnevision X1 Plus板卡运行。

iOnevision X1 Plus应用程序交叉编译工具链安装包，主要包含：

- AArch64交叉编译器；
- EazyAI相关库；
- amba_gst_helper相关库；

具体安装和使用方法可见快速使用手册中的第4章
```

---

### amba_gst_helper.zip

iOnevision X1 Plus视频应用开发组件，封装了部分常用GStreamer视频处理流程，主要包含：

- `amba_gst_helper`公开头文件；
- 视频处理组件源码；
- RTSP网络推流示例；
- MP4循环录像示例；
- 视频文件播放示例；
- 视频解码与AI推理示例；
- 多路视频处理示例；
- UVC MJPEG应用示例。

该组件适合开发RTSP推流、录像、视频播放、视频解码以及视频与AI结合的应用程序。

---

### eazyai.rar

iOnevision X1 Plus AI应用开发组件，主要包含：

- EazyAI应用示例源码；
- AI模型输入与预处理代码；
- AI推理调用示例；
- YOLO检测、分割、跟踪等后处理代码；
- EazyAI单元测试程序；
- Lua模型配置示例；
- EazyAI客户端和服务端示例。

该组件适合开发目标检测、目标跟踪、图像分割、人体姿态、深度估计等AI应用。

## 使用范围说明

本目录提供的是iOnevision X1 Plus应用开发SDK，主要用于AI推理、视频处理、RTSP推流、录像和用户应用开发。

本SDK不包含完整系统镜像构建、Linux内核编译、设备树修改及Sensor内核驱动开发环境。具体编译和使用方法可参考《iOnevision X1 Plus快速使用手册》的应用开发相关章节。

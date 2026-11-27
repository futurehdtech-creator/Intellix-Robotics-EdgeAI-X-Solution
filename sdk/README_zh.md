# EdgeAI X1 Plus 应用开发SDK

本目录提供 EdgeAI X1 Plus 开发板的应用开发组件，主要用于AI推理、视频处理、RTSP推流、录像和其他用户应用开发。

用户可以在x86_64 Linux系统中使用交叉编译工具链编译程序，再将生成的AArch64程序复制到EdgeAI X1 Plus开发板运行。

## 1. 交叉编译工具链

由于交叉编译工具链文件较大，不直接保存在普通Git仓库中。

请从本项目的GitHub Releases页面下载EdgeAI X1 Plus应用开发所需的交叉编译工具链：

[GitHub Releases](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases)

交叉编译工具链主要包含：

- AArch64交叉编译器；
- 目标板Sysroot；
- EazyAI相关开发库；
- `amba_gst_helper`相关开发库；
- 应用程序编译所需的头文件和链接库。

具体工具链版本和使用说明以对应Release中的说明为准。

## 2. amba_gst_helper

文件：

```text
amba_gst_helper.tar.gz
```

`amba_gst_helper`是EdgeAI X1 Plus视频应用开发组件，主要包含：

- `amba_gst_helper`相关头文件和源码；
- GStreamer视频处理示例；
- RTSP网络推流示例；
- MP4循环录像示例；
- 视频文件播放示例；
- 视频解码与AI推理示例；
- 多路视频处理示例；
- UVC MJPEG应用示例。

该组件适合开发RTSP推流、录像、视频播放、视频解码以及视频与AI结合的应用程序。

## 3. EazyAI

文件：

```text
eazyai.rar
```

EazyAI是EdgeAI X1 Plus AI应用开发组件，主要包含：

- EazyAI应用示例源码；
- AI模型输入和预处理代码；
- AI推理接口调用示例；
- 目标检测和目标跟踪示例；
- 实例分割和人体姿态估计示例；
- AI模型后处理代码；
- Lua模型配置示例；
- EazyAI客户端和服务端示例。

该组件适合开发目标检测、目标跟踪、实例分割、人体姿态估计、相对深度估计等AI应用。

## 4. 使用范围

本目录提供的是EdgeAI X1 Plus用户态应用开发组件，主要用于：

- AI推理；
- 视频处理；
- RTSP推流；
- 视频录像；
- 视频播放和解码；
- 用户应用程序开发。

本目录不包含完整系统镜像构建、Linux内核编译、设备树修改和Sensor内核驱动开发环境。

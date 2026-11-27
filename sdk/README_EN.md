# EdgeAI X1 Plus Application Development SDK

This directory provides application-development components for the EdgeAI X1 Plus development board. They are primarily intended for AI inference, video processing, RTSP streaming, recording, and other user-application development.

Applications can be cross-compiled on an x86_64 Linux system and the resulting AArch64 programs copied to the EdgeAI X1 Plus development board for execution.

## 1. Cross-Compilation Toolchain

Because the cross-compilation toolchain is large, it is not stored directly in the regular Git repository.

Download the cross-compilation toolchain required for EdgeAI X1 Plus application development from this project's GitHub Releases page:

[GitHub Releases](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases)

The cross-compilation toolchain mainly contains:

- An AArch64 cross-compiler;
- The target-board sysroot;
- EazyAI development libraries;
- `amba_gst_helper` development libraries;
- Headers and link libraries required to build applications.

Refer to the notes for the corresponding release for the exact toolchain version and usage instructions.

## 2. amba_gst_helper

File:

```text
amba_gst_helper.tar.gz
```

`amba_gst_helper` is a video-application development component for EdgeAI X1 Plus. It mainly contains:

- `amba_gst_helper` headers and source code;
- GStreamer video-processing examples;
- RTSP network-streaming examples;
- MP4 loop-recording examples;
- Video-file playback examples;
- Video-decoding and AI-inference examples;
- Multi-channel video-processing examples;
- UVC MJPEG application examples.

This component is suitable for developing applications that combine RTSP streaming, recording, video playback, video decoding, and video with AI.

## 3. EazyAI

File:

```text
eazyai.rar
```

EazyAI is an AI-application development component for EdgeAI X1 Plus. It mainly contains:

- EazyAI application example source code;
- AI model input and preprocessing code;
- AI inference API examples;
- Object-detection and object-tracking examples;
- Instance-segmentation and human-pose-estimation examples;
- AI model post-processing code;
- Lua model-configuration examples;
- EazyAI client and server examples.

This component is suitable for developing AI applications such as object detection, object tracking, instance segmentation, human pose estimation, and relative depth estimation.

## 4. Scope

This directory provides EdgeAI X1 Plus user-space application-development components, primarily for:

- AI inference;
- Video processing;
- RTSP streaming;
- Video recording;
- Video playback and decoding;
- User-application development.

This directory does not include a complete system-image build environment, Linux kernel compilation, device-tree modification, or sensor kernel-driver development.

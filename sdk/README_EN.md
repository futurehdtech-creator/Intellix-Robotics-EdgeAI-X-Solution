# iOnevision X1 Plus Application Development SDK

This directory provides the cross-compilation toolchain, AI application examples, and video application examples required for iOnevision X1 Plus application development. Applications can be compiled on an x86_64 Linux system and copied to the iOnevision X1 Plus board for execution.

The iOnevision X1 Plus application cross-compilation toolchain package includes:

- AArch64 cross compiler
- EazyAI libraries
- amba_gst_helper libraries

See Chapter 4 of the *iOnevision X1 Plus Quick Start Manual* for installation and usage instructions.

## amba_gst_helper.zip

The iOnevision X1 Plus video application development component encapsulates common GStreamer video processing workflows and includes:

- Public `amba_gst_helper` headers
- Video processing component source code
- RTSP network streaming examples
- MP4 loop-recording examples
- Video playback examples
- Video decoding and AI inference examples
- Multi-stream video processing examples
- UVC MJPEG applications

This component is suitable for developing RTSP streaming, recording, playback, video decoding, and applications that combine video processing with AI.

## eazyai.rar

The iOnevision X1 Plus AI application development component includes:

- EazyAI application source code
- AI model input and preprocessing code
- AI inference examples
- Post-processing code for detection, segmentation, and tracking
- EazyAI unit test programs
- Lua model configuration examples
- EazyAI client and server examples

This component is suitable for object detection, object tracking, image segmentation, human pose estimation, depth estimation, and related AI applications.

## Usage Scope

This directory provides the iOnevision X1 Plus application development SDK, primarily for AI inference, video processing, RTSP streaming, recording, and user application development.

The SDK does not include a complete system image build environment, Linux kernel compilation, device tree modification, or Sensor kernel driver development. Refer to the application development chapters in the *iOnevision X1 Plus Quick Start Manual* for build and usage instructions.

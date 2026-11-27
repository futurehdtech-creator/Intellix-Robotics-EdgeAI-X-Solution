# iOnevision EdgeAI X Series Boards & Solutions

iOnevision EdgeAI X series development boards, AI example applications, SDKs, and technical documentation.

> 📷 **[To be added: repository header product image]**
>
> Suggested path:
>
> `doc/images/edgeai-x1-plus/product-overview.jpg`

---

## 1. Repository Overview

This repository is maintained by **iOnevision** and provides resources for the company's EdgeAI development boards, including:

- Product information;
- Example applications and development guides;
- AI example applications;
- Application development resources;
- SDK and cross-compilation toolchain documentation;
- Deployment and testing documentation;
- Software updates and release packages.

The current flagship product is the **EdgeAI X1 Plus**.

EdgeAI X1 Plus is a development board designed for intelligent video and edge-vision applications. It supports hardware-level real-time synchronized image acquisition, flexible high-quality ISP processing, efficient operators and AI inference, model-specific unstructured sparsity, video encoding and decoding, and high-bandwidth network transmission.

Future iOnevision development boards will be added to this repository using a consistent product directory and documentation structure.

---

## 2. Product List

| Product | Positioning | Key Capabilities | Status | Documentation |
| --- | --- | --- | --- | --- |
| EdgeAI X1 Plus | EdgeAI intelligent-vision development board | Image acquisition, ISP processing, AI inference, video encoding/decoding, and network transmission | Primary maintained product | [View application examples](EdgeAI_X1_Plus/ai_examples/README_en.md) |
| Future products | To be announced | To be added | Planned | To be added |

---

## 3. EdgeAI X1 Plus

### 3.1 Product Positioning

EdgeAI X1 Plus is an intelligent-vision development board from iOnevision. It can be used as a development and validation platform for EdgeAI solutions.

The board features a modular design and is intended for applications such as:

- Intelligent cameras;
- Robot vision;
- Industrial vision;
- Edge AI terminals;
- Multi-sensor image acquisition;
- Intelligent video analytics;
- Video gateways;
- Remote monitoring and network-video applications.

> 📷 **[EdgeAI X1 Plus development board front view]**

<p align="center">
  <img src="doc/images/board-front.jpg"
       alt="EdgeAI X1 Plus development board front view"
       width="420"
       height="550">
</p>

> 📷 **[EdgeAI X1 Plus application setup]**

<p align="center">
  <img src="doc/images/application-overview.jpg"
       alt="EdgeAI X1 Plus application overview"
       width="640">
</p>

### 3.2 Key Capabilities

EdgeAI X1 Plus can be used for:

- MIPI camera image acquisition;
- ISP image processing;
- AI model inference;
- Object detection and tracking;
- Human pose estimation;
- Face privacy mosaicing;
- Image semantic segmentation;
- Monocular relative-depth estimation;
- Single-camera and dual-camera AI processing;
- Video encoding and decoding;
- RTSP and other network-video applications;
- LCD image display;
- Custom application development.

For application examples, see:

- [AI Example Applications](EdgeAI_X1_Plus/ai_examples/README_en.md)
- [LCD Display Example](EdgeAI_X1_Plus/lcd_vout_example/README_en.md)

---

## 4. Feature Showcase

This section showcases the main features currently implemented on EdgeAI X1 Plus.

### 4.1 Dual-Camera AI Processing

This feature is used to validate multi-camera image acquisition, including hardware-level real-time synchronization between two cameras, synchronized ISP exposure parameters, dual-stream image stitching, heterogeneous sensor fusion, fisheye distortion correction, and high-frame-rate processing performance.

> 🎞️ **[Dual-camera AI processing GIF]**
>
> Suggested path:
>
> `doc/video/edgeai-x1-plus/dual-camera-demo.gif`

### 4.2 Object Detection and Tracking

Detects objects in video frames and continuously tracks them.

> 🎞️ **[Object detection and tracking GIF]**

<p align="center">
  <img src="doc/video/yolo26s_det_416_8s.gif"
       alt="EdgeAI X1 Plus object detection demo"
       width="640">
</p>

### 4.3 Human Pose Estimation

Detects human keypoints and generates pose skeletons.

> 🎞️ **[Human pose estimation GIF]**

<p align="center">
  <img src="doc/video/yolo26s_pose_416_8s.gif"
       alt="EdgeAI X1 Plus human pose estimation demo"
       width="640">
</p>

### 4.4 Face Privacy Protection

Detects faces in video frames and applies mosaic effects to protect personal privacy.

> 🎞️ **[Face mosaic result GIF]**

<p align="center">
  <img src="doc/video/yolo26s_face_mosaic_416_8s.gif"
       alt="EdgeAI X1 Plus face privacy mosaic demo"
       width="640">
</p>

### 4.5 Image Segmentation

Performs pixel-level classification of objects or regions in an image.

> 🎞️ **[Image segmentation result GIF]**

<p align="center">
  <img src="doc/video/yolo26s_seg_416_8s.gif"
       alt="EdgeAI X1 Plus image segmentation demo"
       width="640">
</p>

---

## 5. Getting Started with the Repository

### 5.1 Step 1: Clone the Repository

Using HTTPS:

```bash
git clone https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution.git
```

Enter the repository directory:

```bash
cd Intellix-Robotics-EdgeAI-X-Solution
```

Alternatively, select the following option on the GitHub webpage:

```text
Code → Download ZIP
```

A ZIP download does not include Git history and is suitable for users who only need to view the resources or run the examples.

### 5.2 Step 2: Select a Product and Example

The example applications for the EdgeAI X1 Plus board are located in:

```text
EdgeAI_X1_Plus/
```

Select the content you need:

- [AI Example Applications](EdgeAI_X1_Plus/ai_examples/README_en.md)
- [LCD Display Example](EdgeAI_X1_Plus/lcd_vout_example/README_en.md)

### 5.3 Step 3: Select a Usage Scenario

#### Run AI Example Applications

Read:

- [AI Example Applications](EdgeAI_X1_Plus/ai_examples/README_en.md)

The AI examples are located in:

```text
EdgeAI_X1_Plus/ai_examples/
```

#### Run the LCD Display Example

Read:

- [LCD Display Example](EdgeAI_X1_Plus/lcd_vout_example/README_en.md)

The LCD display example is located in:

```text
EdgeAI_X1_Plus/lcd_vout_example/
```

#### Develop Applications

Read:

- [SDK and Toolchain Documentation](sdk/README_en.md)

The cross-compilation toolchain is currently distributed through GitHub Releases.

---

## 6. Repository Structure

```text
Intellix-Robotics-EdgeAI-X-Solution/
├── EdgeAI_X1_Plus/       EdgeAI X1 Plus application examples
├── sdk/                  SDK, build environment, and related documentation
├── doc/                  Shared documentation, images, and demo media
│   ├── images/
│   └── video/
├── README_zh.md          Chinese repository overview
├── README_en.md          English repository overview
└── LICENSE
```

## 7. Documentation

| Document | Path |
| --- | --- |
| AI Example Applications | [README_en.md](EdgeAI_X1_Plus/ai_examples/README_en.md) |
| LCD Display Example | [README_en.md](EdgeAI_X1_Plus/lcd_vout_example/README_en.md) |
| SDK and Toolchain Documentation | [README_en.md](sdk/README_en.md) |
| Software Releases and Downloads | [GitHub Releases](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases/latest) |

---

## 8. Software Releases and Downloads

Large installation packages, cross-compilation toolchains, prebuilt programs, and customer runtime packages are distributed through GitHub Releases.

Download the latest release:

- [Latest Release](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases/latest)

View all previous releases:

- [All Releases](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases)

Select files according to the following information:

- Development board model;
- SDK version;
- Toolchain version;
- System firmware version;
- AI example application version;
- Compatibility information on the Release page.

This README does not hard-code a specific Release tag. When a new tag is published, the Latest Release link above will continue to point to the latest stable release.

---

## 9. Versions and Compatibility

Different software, SDK, toolchain, and system firmware versions may have specific compatibility requirements.

Before use, confirm the following:

| Item | What to Confirm |
| --- | --- |
| Development board | Whether the board is an EdgeAI X1 Plus |
| System firmware | Whether it meets the requirements of the current examples |
| SDK | Whether it matches the current development package |
| Cross-compilation toolchain | Whether it matches the SDK version |
| AI example applications | Whether they support the current board and system version |
| Release assets | Whether they correspond to the current product and software version |

For detailed compatibility information, refer to the relevant product documentation and Release notes.

---

## 10. License

For the licensing terms and usage restrictions of this repository, see:

- [LICENSE](LICENSE)

Some SDKs, toolchains, models, third-party libraries, or prebuilt files may be subject to separate license terms. Before use or redistribution, also review the license information in the corresponding directories or Release assets.

## 11. Contact iOnevision

Email: service_support@intellix-robotics.com

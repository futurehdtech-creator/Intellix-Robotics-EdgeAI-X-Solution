# iOneVision EdgeAI X Series Boards & Solutions

English | [简体中文](README_zh-CN.md)

iOneVision EdgeAI X series development boards, AI example applications, SDKs, and technical documentation.

## iOneVision EDGE AI Vision Computing Platform | Product Specifications Overview

iOneVision Edge AI vision computing platforms are designed for on-device AI inference, multi-camera perception, intelligent video analytics, and video processing from 4K to 8K.

<table>
  <thead>
    <tr>
      <th>Specification</th>
      <th>EdgeAI X1 Plus</th>
      <th>EdgeAI X3</th>
      <th>EdgeAI X10</th>
      <th>EdgeAI X30</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td></td>
      <td>Small-form-factor 4K+ Vision AI<br>Dual CMOS sensor inputs</td>
      <td>High-performance 4K+ Vision AI</td>
      <td>High-performance Vision AI with precise hardware synchronization</td>
      <td>High-performance 8K60 Vision AI</td>
    </tr>
    <tr>
      <td><strong>Applications</strong></td>
      <td colspan="4">High-quality smart AI cameras<br>Intelligent robot control and environmental perception<br>Edge AI computing servers<br>Industrial automation and smart manufacturing<br>Smart cities and security<br>Robot data acquisition</td>
    </tr>
    <tr>
      <td><strong>CPU / OS</strong></td>
      <td>5 nm dual-core Cortex-A76<br>Linux</td>
      <td>5 nm dual-core Cortex-A76<br>Linux</td>
      <td>5 nm dual-core Cortex-A76<br>Linux</td>
      <td>4 nm quad-core Cortex-A73<br>Linux</td>
    </tr>
    <tr>
      <td><strong>NPU</strong></td>
      <td>6 TOPS INT8</td>
      <td>32 TOPS INT8</td>
      <td>12 TOPS INT8</td>
      <td>48 TOPS INT8</td>
    </tr>
    <tr>
      <td><strong>AI Models</strong></td>
      <td colspan="4">Detection / Segmentation / Classification / Tracking / LSTM / LLM</td>
    </tr>
    <tr>
      <td><strong>CMOS Sensors</strong></td>
      <td>2 × 8 MP<br>Sony / OV / ON Semiconductor / SmartSens</td>
      <td>3 × 8 MP<br>Sony / OV / ON Semiconductor / SmartSens</td>
      <td>8 × 2 MP<br>Sony / OV / ON Semiconductor / SmartSens</td>
      <td>1 × 8K30 + 3 × 4K30<br>Sony / OV / ON Semiconductor / SmartSens</td>
    </tr>
    <tr>
      <td><strong>ISP</strong></td>
      <td>Low-light and backlight processing<br>Distortion correction<br>EIS<br>Multi-camera stitching</td>
      <td>Low-light and backlight processing<br>Distortion correction<br>EIS<br>Multi-camera stitching</td>
      <td>8K30 HDR<br>LDC<br>Dewarping</td>
      <td>8K60 HDR<br>LDC<br>Dewarping</td>
    </tr>
    <tr>
      <td><strong>Video Codecs</strong></td>
      <td>H.264 / H.265 / MJPEG</td>
      <td>H.264 / H.265 / MJPEG</td>
      <td>H.264 / H.265 / MJPEG</td>
      <td>H.264 / H.265 / MJPEG</td>
    </tr>
    <tr>
      <td><strong>DRAM</strong></td>
      <td>High-performance LPDDR4x</td>
      <td>High-performance LPDDR5x</td>
      <td>High-performance LPDDR5x</td>
      <td>High-performance LPDDR5x</td>
    </tr>
    <tr>
      <td><strong>Storage</strong></td>
      <td>256 GB eMMC<br>TF card expansion</td>
      <td>256 GB eMMC<br>TF card expansion</td>
      <td>256 GB eMMC<br>TF card expansion</td>
      <td>256 GB eMMC<br>TF card expansion</td>
    </tr>
    <tr>
      <td><strong>Network</strong></td>
      <td>1 × Gigabit Ethernet</td>
      <td>2 × Gigabit Ethernet</td>
      <td>2 × Gigabit Ethernet</td>
      <td>2 × Gigabit Ethernet</td>
    </tr>
    <tr>
      <td><strong>Interfaces / Display</strong></td>
      <td>USB 3.2 Host<br>USB 2.0 Debug</td>
      <td>USB 3.2 Host<br>USB 2.0 Debug<br>PCIe 3.0<br>1 × HDMI 2.0a (4K30)</td>
      <td>USB 3.2 Host<br>USB 2.0 Debug<br>PCIe 3.0<br>1 × HDMI 2.0a (4K30)</td>
      <td>USB 3.2 Host<br>USB 2.0 Debug<br>PCIe 3.0<br>1 × HDMI 2.0a (4K30)</td>
    </tr>
    <tr>
      <td><strong>Operating Temperature</strong></td>
      <td>−25 °C to 85 °C</td>
      <td>−25 °C to 85 °C</td>
      <td>−25 °C to 85 °C</td>
      <td>−25 °C to 85 °C</td>
    </tr>
    <tr>
      <td><strong>Power Consumption</strong></td>
      <td>&lt; 1 W at 6 TOPS</td>
      <td>&lt; 8 W at 32 TOPS</td>
      <td>&lt; 5 W at 12 TOPS</td>
      <td>10 W at 32 TOPS</td>
    </tr>
    <tr>
      <td><strong>Dimensions</strong></td>
      <td>45 × 30 × 5 mm</td>
      <td>60 × 30 × 3 mm</td>
      <td>190 × 130 × 50 mm</td>
      <td>100 × 130 × 50 mm</td>
    </tr>
    <tr>
      <td><strong>Technical Support</strong></td>
      <td colspan="4">Hardware design / Driver development / Sensor integration / ISP tuning / Algorithm development and support / Manufacturing</td>
    </tr>
  </tbody>
</table>

---

## 1. Repository Overview

This repository is maintained by **iOneVision** and provides resources for the company's EdgeAI development boards, including:

- Product information;
- Example applications and development guides;
- AI example applications;
- Application development resources;
- SDK and cross-compilation toolchain documentation;
- Deployment and testing documentation;
- Software updates and release packages.

The current flagship product is the **EdgeAI X1 Plus**.

EdgeAI X1 Plus is a development board designed for intelligent video and edge-vision applications. It supports hardware-level real-time synchronized image acquisition, flexible high-quality ISP processing, efficient operators and AI inference, model-specific unstructured sparsity, video encoding and decoding, and high-bandwidth network transmission.

The repository currently provides software resources for EdgeAI X1 Plus. Software resources for other platforms will be added progressively.

---

## 2. Repository Availability

| Product | Repository Status | Available Content |
| --- | --- | --- |
| EdgeAI X1 Plus | Actively maintained | AI examples, LCD example, SDK documentation, and release packages |
| EdgeAI X3 | Product specifications available | Software resources to be added |
| EdgeAI X10 | Product specifications available | Software resources to be added |
| EdgeAI X30 | Product specifications available | Software resources to be added |

---

## 3. EdgeAI X1 Plus

### 3.1 Product Positioning

EdgeAI X1 Plus is an intelligent-vision development board from iOneVision. It can be used as a development and validation platform for EdgeAI solutions.

The board features a modular design and is intended for applications such as:

- Intelligent cameras;
- Robot vision;
- Industrial vision;
- Edge AI terminals;
- Multi-sensor image acquisition;
- Intelligent video analytics;
- Video gateways;
- Remote monitoring and network-video applications.

> 📷 **[EdgeAI X1 Plus development board]**

<p align="center">
  <img src="doc/images/board-front.jpg"
       alt="EdgeAI X1 Plus development board"
       width="420"
       height="720">
</p>

> 📷 **[EdgeAI X1 Plus application scenarios]**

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

### 4.1 Dual-CMOS Sensor ISP & Stitching & AI Processing

This feature is used to validate multi-camera image acquisition, including hardware-level real-time synchronization between two cameras, synchronized ISP exposure parameters, dual-stream image stitching, heterogeneous sensor fusion, fisheye distortion correction, and high-frame-rate processing performance.

> 🎞️ **[Dual-CMOS Sensor ISP & Stitching]**

<p align="center">
  <img src="doc/images/dual_sensor.png"
       alt="EdgeAI X1 Plus dual-stream image stitching"
       width="640">
</p>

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
├── README.md             English repository overview
├── README_zh-CN.md       Chinese repository overview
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

## 11. Contact iOneVision

Email: service_support@intellix-robotics.com

# iOneVision EdgeAI X 系列开发板与解决方案

[English](README.md) | 简体中文

iOneVision EdgeAI X 系列开发板、AI 示例程序、SDK 及技术文档。

## iOneVision Edge AI 视觉计算平台｜产品规格总览

iOneVision Edge AI 视觉计算平台面向端侧 AI 推理、多摄像头感知、智能视频分析以及 4K 至 8K 视频处理等应用场景。

<table>
  <thead>
    <tr>
      <th>规格项目</th>
      <th>EdgeAI X1 Plus</th>
      <th>EdgeAI X3</th>
      <th>EdgeAI X10</th>
      <th>EdgeAI X30</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td></td>
      <td>紧凑型 4K+ Vision AI<br>双路 CMOS 传感器输入</td>
      <td>高性能 4K+ Vision AI</td>
      <td>支持精确硬件同步的高性能 Vision AI</td>
      <td>高性能 8K60 Vision AI</td>
    </tr>
    <tr>
      <td><strong>应用场景</strong></td>
      <td colspan="4">
        高质量智能 AI 摄像机<br>
        智能机器人控制与环境感知<br>
        边缘 AI 计算服务器<br>
        工业自动化与智能制造<br>
        智慧城市与智能安防<br>
        机器人数据采集
      </td>
    </tr>
    <tr>
      <td><strong>CPU / 操作系统</strong></td>
      <td>5 nm 双核 Cortex-A76<br>Linux</td>
      <td>5 nm 双核 Cortex-A76<br>Linux</td>
      <td>5 nm 双核 Cortex-A76<br>Linux</td>
      <td>4 nm 四核 Cortex-A73<br>Linux</td>
    </tr>
    <tr>
      <td><strong>NPU</strong></td>
      <td>6 TOPS INT8</td>
      <td>32 TOPS INT8</td>
      <td>12 TOPS INT8</td>
      <td>48 TOPS INT8</td>
    </tr>
    <tr>
      <td><strong>AI 模型</strong></td>
      <td colspan="4">目标检测 / 图像分割 / 图像分类 / 目标跟踪 / LSTM / LLM</td>
    </tr>
    <tr>
      <td><strong>CMOS 传感器</strong></td>
      <td>2 × 8 MP<br>Sony / OV / ON Semiconductor / SmartSens</td>
      <td>3 × 8 MP<br>Sony / OV / ON Semiconductor / SmartSens</td>
      <td>8 × 2 MP<br>Sony / OV / ON Semiconductor / SmartSens</td>
      <td>1 × 8K30 + 3 × 4K30<br>Sony / OV / ON Semiconductor / SmartSens</td>
    </tr>
    <tr>
      <td><strong>ISP</strong></td>
      <td>低照度与逆光处理<br>畸变校正<br>电子图像防抖（EIS）<br>多摄像头图像拼接</td>
      <td>低照度与逆光处理<br>畸变校正<br>电子图像防抖（EIS）<br>多摄像头图像拼接</td>
      <td>8K30 HDR<br>镜头畸变校正（LDC）<br>图像去畸变</td>
      <td>8K60 HDR<br>镜头畸变校正（LDC）<br>图像去畸变</td>
    </tr>
    <tr>
      <td><strong>视频编解码</strong></td>
      <td>H.264 / H.265 / MJPEG</td>
      <td>H.264 / H.265 / MJPEG</td>
      <td>H.264 / H.265 / MJPEG</td>
      <td>H.264 / H.265 / MJPEG</td>
    </tr>
    <tr>
      <td><strong>内存</strong></td>
      <td>高性能 LPDDR4x</td>
      <td>高性能 LPDDR5x</td>
      <td>高性能 LPDDR5x</td>
      <td>高性能 LPDDR5x</td>
    </tr>
    <tr>
      <td><strong>存储</strong></td>
      <td>256 GB eMMC<br>支持 TF 卡扩展</td>
      <td>256 GB eMMC<br>支持 TF 卡扩展</td>
      <td>256 GB eMMC<br>支持 TF 卡扩展</td>
      <td>256 GB eMMC<br>支持 TF 卡扩展</td>
    </tr>
    <tr>
      <td><strong>网络</strong></td>
      <td>1 × 千兆以太网</td>
      <td>2 × 千兆以太网</td>
      <td>2 × 千兆以太网</td>
      <td>2 × 千兆以太网</td>
    </tr>
    <tr>
      <td><strong>接口 / 显示</strong></td>
      <td>USB 3.2 Host<br>USB 2.0 Debug</td>
      <td>USB 3.2 Host<br>USB 2.0 Debug<br>PCIe 3.0<br>1 × HDMI 2.0a（4K30）</td>
      <td>USB 3.2 Host<br>USB 2.0 Debug<br>PCIe 3.0<br>1 × HDMI 2.0a（4K30）</td>
      <td>USB 3.2 Host<br>USB 2.0 Debug<br>PCIe 3.0<br>1 × HDMI 2.0a（4K30）</td>
    </tr>
    <tr>
      <td><strong>工作温度</strong></td>
      <td>−25 ℃～85 ℃</td>
      <td>−25 ℃～85 ℃</td>
      <td>−25 ℃～85 ℃</td>
      <td>−25 ℃～85 ℃</td>
    </tr>
    <tr>
      <td><strong>功耗</strong></td>
      <td>< 1 W at 6 TOPS</td>
      <td>< 8 W at 32 TOPS</td>
      <td>< 5 W at 12 TOPS</td>
      <td>< 10 W at 32 TOPS</td>
    </tr>
    <tr>
      <td><strong>尺寸</strong></td>
      <td>45 × 30 × 5 mm</td>
      <td>60 × 30 × 3 mm</td>
      <td>190 × 130 × 50 mm</td>
      <td>100 × 130 × 50 mm</td>
    </tr>
    <tr>
      <td><strong>技术支持</strong></td>
      <td colspan="4">硬件设计 / 驱动开发 / 传感器集成 / ISP 调优 / 算法开发与支持 / 生产制造支持</td>
    </tr>
  </tbody>
</table>







---

## 1. 仓库介绍

本仓库由 **iOneVision** 维护，用于提供公司 EdgeAI 开发板相关的：

- 产品资料；
- 示例程序与开发说明；
- AI 示例程序；
- 应用开发资料；
- SDK 和编译工具链说明；
- 部署与测试文档；
- 软件更新与发布包。

当前主推产品为 **EdgeAI X1 Plus**。

EdgeAI X1 Plus 是面向智能视频和边缘视觉应用的开发板，可用于实时硬同步的图像采集、灵活优质的ISP处理、高效的算子及AI 推理、特有的模型非结构化稀疏特性、视频编解码、高带宽网络传输等场景。

本仓库目前提供 EdgeAI X1 Plus 的软件资源，其他平台的软件资源将在后续逐步补充。

---

## 2. 仓库内容状态

| 产品 | 仓库状态 | 当前提供内容 |
| --- | --- | --- |
| EdgeAI X1 Plus | 主要维护产品 | AI 示例、LCD 示例、SDK 说明和发布包 |
| EdgeAI X3 | 已提供产品规格 | 软件资源后续补充 |
| EdgeAI X10 | 已提供产品规格 | 软件资源后续补充 |
| EdgeAI X30 | 已提供产品规格 | 软件资源后续补充 |


---

## 3. EdgeAI X1 Plus

### 3.1 产品定位

EdgeAI X1 Plus 是 iOneVision 推出的智能视觉开发板，可作为 EdgeAI 解决方案的开发和验证平台。

开发板采用模块化设计，面向以下应用方向：

- 智能摄像机；
- 机器人视觉；
- 工业视觉；
- 边缘 AI 终端；
- 多传感器图像采集；
- 智能视频分析；
- 视频网关；
- 远程监控和网络视频应用。

> 📷 **【EdgeAI X1 Plus 开发板】**

<p align="center">
  <img src="doc/images/board-front.jpg"
       alt="EdgeAI X1 Plus development board"
       width="420"
       height="720">
</p>

> 📷 **【EdgeAI X1 Plus 应用场景图片】**

<p align="center">
  <img src="doc/images/application-overview.jpg"
       alt="EdgeAI X1 Plus application overview"
       width="640">
</p>

### 3.2 主要能力

EdgeAI X1 Plus 可用于完成以下工作：

- MIPI 摄像头图像采集；
- ISP 图像处理；
- AI 模型推理；
- 目标检测与跟踪；
- 人体姿态估计；
- 人脸隐私马赛克；
- 图像语义分割；
- 单目相对深度估计；
- 单摄像头和双摄像头 AI 处理；
- 视频编码与解码；
- RTSP 等网络视频应用；
- LCD 图像显示；
- 自定义应用开发。

具体应用示例请参阅：

- [AI 示例程序说明](EdgeAI_X1_Plus/ai_examples/README_zh.md)
- [LCD 显示示例说明](EdgeAI_X1_Plus/lcd_vout_example/README_zh.md)

---

## 4. 功能展示

本节用于展示 EdgeAI X1 Plus 当前已经实现的主要功能。

### 4.1 双摄像头处理

用于验证多摄像头图像采集，包括2个摄像头的硬实时同步，同步的ISP曝光参数，双路图像拼接，异构传感器融合、鱼眼畸变矫正及高帧率处理性能。

> 🎞️ **【双路图像拼接】**
<p align="center">
  <img src="doc/images/dual_sensor.png"
       alt="EdgeAI X1 Plus application overview"
       width="640">
</p>


### 4.2 目标检测与跟踪

用于识别视频画面中的目标，并对目标进行持续跟踪。

> 🎞️ **【目标检测与跟踪 GIF】**
<p align="center">
  <img src="doc/video/yolo26s_det_416_8s.gif"
       alt="EdgeAI X1 Plus object detection demo"
       width="640">
</p>

### 4.3 人体姿态估计

用于检测人体关键点并生成姿态骨架。

> 🎞️ **【人体姿态估计 GIF】**
<p align="center">
  <img src="doc/video/yolo26s_pose_416_8s.gif"
       alt="EdgeAI X1 Plus object detection demo"
       width="640">
</p>

### 4.4 人脸隐私保护

用于检测画面中的人脸，并通过马赛克方式进行隐私保护。

> 📷 **【人脸马赛克处理前后对比图】**
<p align="center">
  <img src="doc/video/yolo26s_face_mosaic_416_8s.gif"
       alt="EdgeAI X1 Plus object detection demo"
       width="640">
</p>

### 4.5 图像分割

用于对画面中的目标或区域进行像素级分类。

> 📷 **【图像分割结果图】**
<p align="center">
  <img src="doc/video/yolo26s_seg_416_8s.gif"
       alt="EdgeAI X1 Plus object detection demo"
       width="640">
</p>

---

## 5. 开始使用仓库

### 5.1 第一步：克隆仓库

使用 HTTPS：

```bash
git clone https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution.git
```

进入仓库：
```
cd Intellix-Robotics-EdgeAI-X-Solution
```

也可以直接在 GitHub 网页中选择：

```
Code → Download ZIP
```

使用 ZIP 下载时不会包含 Git 版本历史，适合只需要查看资料或运行示例的用户。

### 5.2 第二步：选择产品与示例

当前 EdgeAI X1 Plus Board的示例程序位于：

```
EdgeAI_X1_Plus/
```

根据需要选择对应内容：

- [AI 示例程序说明](EdgeAI_X1_Plus/ai_examples/README_zh.md)
- [LCD 显示示例说明](EdgeAI_X1_Plus/lcd_vout_example/README_zh.md)

### 5.3 第三步：选择使用方式

#### 运行 AI 示例程序

阅读：

- [AI 示例程序说明](EdgeAI_X1_Plus/ai_examples/README_zh.md)

AI 示例程序位于：

```
EdgeAI_X1_Plus/ai_examples/
```

#### 运行 LCD 显示示例

阅读：

- [LCD 显示示例说明](EdgeAI_X1_Plus/lcd_vout_example/README_zh.md)

LCD 显示示例位于：

```
EdgeAI_X1_Plus/lcd_vout_example/
```

#### 进行应用开发

阅读：

- [SDK 与工具链说明](sdk/README_zh.md)

目前编译工具链需要通过 GitHub Release 提供。

---

## 6. 仓库目录

```
Intellix-Robotics-EdgeAI-X-Solution/
├── EdgeAI_X1_Plus/       EdgeAI X1 Plus 应用示例程序
├── sdk/                  SDK、编译环境及相关说明
├── doc/                  仓库公共文档、图片和演示资源
│   ├── images/         
│   └── video/            
├── README.md             英文仓库介绍
├── README_zh-CN.md       中文仓库介绍
└── LICENSE               
```


## 7. 文档入口

|文档|路径|
|---|---|
|AI 示例程序说明|[README_zh.md](EdgeAI_X1_Plus/ai_examples/README_zh.md)|
|LCD 显示示例说明|[README_zh.md](EdgeAI_X1_Plus/lcd_vout_example/README_zh.md)|
|SDK 与工具链说明|[README_zh.md](sdk/README_zh.md)|
|软件发布与下载|[GitHub Releases](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases/latest)|

---

## 8. 软件发布与下载

较大的安装包、编译工具链、预编译程序和客户运行包目前通过 GitHub Releases 提供。

下载最新发布版本：

- [Latest Release](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases/latest)

查看全部历史版本：

- [All Releases](https://github.com/futurehdtech-creator/Intellix-Robotics-EdgeAI-X-Solution/releases)

推荐根据以下信息选择文件：

- 开发板型号；
- SDK 版本；
- 工具链版本；
- 系统固件版本；
- AI 示例程序版本；
- Release 页面中的兼容性说明。

README 中不固定填写某个 Release Tag。即使以后发布新的 Tag，上面的 Latest Release 链接仍然会指向最新正式版本。

---

## 9. 版本与兼容性

不同版本的软件、SDK、工具链和系统固件之间可能存在兼容性要求。

使用前请确认：

|项目|需要确认的内容|
|---|---|
|开发板型号|是否为 EdgeAI X1 Plus|
|系统固件|是否满足当前示例程序要求|
|SDK|是否与当前开发包匹配|
|编译工具链|是否与 SDK 版本匹配|
|AI 示例程序|是否支持当前板卡和系统版本|
|Release 附件|是否与当前产品及软件版本对应|

详细兼容性信息以具体产品文档和 Release 说明为准。

---

## 10. 许可说明

本仓库的授权和使用限制请参阅：

- [LICENSE](LICENSE)

部分 SDK、工具链、模型、第三方库或预编译文件可能具有独立的授权条款。使用和再分发前，请同时查看相应目录或 Release 附件中的授权说明。


## 11. 联系 iOneVision

邮箱：service_support@intellix-robotics.com

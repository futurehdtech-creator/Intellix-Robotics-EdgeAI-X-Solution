# iOnevision EdgeAI X Series Boards & Solutions

iOnevision EdgeAI X系列开发板、AI 示例程序、开发工具及技术文档。

> 📷 **【待添加：仓库顶部产品宣传主图】**
>
> 建议路径：
>
> `doc/images/edgeai-x1-plus/product-overview.jpg`

---

## 1. 仓库介绍

本仓库由 **iOnevision** 维护，用于提供公司 EdgeAI 开发板相关的：

- 产品资料；
- 示例程序与开发说明；
- AI 示例程序；
- 应用开发资料；
- SDK 和编译工具链说明；
- 部署与测试文档；
- 软件更新与发布包。

当前主推产品为 **EdgeAI X1 Plus**。

EdgeAI X1 Plus 是面向智能视频和边缘视觉应用的开发板，可用于实时硬同步的图像采集、灵活优质的ISP处理、高效的算子及AI 推理、特有的模型非结构化稀疏特性、视频编解码、高带宽网络传输等场景。

后续 iOnevision 发布的新开发板，也会按照统一的产品目录和文档结构加入本仓库。

---

## 2. 产品列表

| 产品 | 产品定位 | 主要能力 | 当前状态 | 使用文档 |
| --- | --- | --- | --- | --- |
| EdgeAI X1 Plus | EdgeAI 智能视觉开发板 | 图像采集、ISP处理、AI 推理、视频编解码、网络传输 | 主要维护产品 | [查看应用示例](EdgeAI_X1_Plus/ai_examples/README_zh.md) |
| 后续产品 | 待发布 | 待补充 | 规划中 | 待补充 |


---

## 3. EdgeAI X1 Plus

### 3.1 产品定位

EdgeAI X1 Plus 是 iOnevision 推出的智能视觉开发板，可作为 EdgeAI 解决方案的开发和验证平台。

开发板采用模块化设计，面向以下应用方向：

- 智能摄像机；
- 机器人视觉；
- 工业视觉；
- 边缘 AI 终端；
- 多传感器图像采集；
- 智能视频分析；
- 视频网关；
- 远程监控和网络视频应用。

> 📷 **【EdgeAI X1 Plus 开发板正面照片】**

<p align="center">
  <img src="doc/images/board-front.jpg"
       alt="EdgeAI X1 Plus application overview"
       width="420"
       height="550">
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

### 4.1 双摄像头 AI 处理

用于验证多摄像头图像采集，包括2个摄像头的硬实时同步，同步的ISP曝光参数，双路图像拼接，异构传感器融合、鱼眼畸变矫正及高帧率处理性能。

> 🎞️ **【双摄像头 AI 处理 GIF】**
>
> 建议路径：
>
> `doc/video/edgeai-x1-plus/dual-camera-demo.gif`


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
├── README_zh.md          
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

## 10. License 查一查开源的规定

本仓库的授权和使用限制请参阅：

- [LICENSE](LICENSE)

部分 SDK、工具链、模型、第三方库或预编译文件可能具有独立的授权条款。使用和再分发前，请同时查看相应目录或 Release 附件中的授权说明。


## 11. 联系iOneVision

邮箱：service_support@intellix-robotics.com

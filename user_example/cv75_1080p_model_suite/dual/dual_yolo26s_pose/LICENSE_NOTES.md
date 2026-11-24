# 许可与来源说明

此交付面向当前项目授权的安霸SDK用户，不声称所有内容都可以开源分发。

- EazyAI/IAV/EFM以及SDK后处理代码/二进制遵守Ambarella SDK许可与保密约束；保留原文件版权声明。未经授权不要将总包上传公开仓库。
- YOLO26检测/姿态/分割原工程基于Ultralytics及相应权重，需核查AGPL-3.0或商业授权。部署不自动豁免相应义务。
- YOLO26s-Face和Lindevs YOLOv8n-Face保留原工程model来源说明；模型卡/上游代码许可证可能不同，不能仅按某个仓库的MIT字样认定所有权重均为MIT。
- DepthAnything VITS14需遵守其代码/权重原许可；OpenCV、Eigen、Lua、FreeType、TBB、zlib、GCC运行库等依其各自许可，原SDK与模型工程保留完整依赖来源。
- 单包manifest记录模型来源和SHA256；源工程位于服务器deploy下。未对任何权重重新声明许可证，也不保证当前模型适合隐私合规/安全关键用途。

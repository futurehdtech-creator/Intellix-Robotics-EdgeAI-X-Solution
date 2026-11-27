# 验证记录：统一外部视频 EFM 入口 v1

日期：2026-11-17～18；2026-11-18封包。适用 CV72 ARCH8 / CV75 ARCH9。本次未连接板端，未修改相机、编码器、Lua、固件或系统环境。

## 已验证

- 复用既有分别真实编译的 16 个目标模型；逐个核对 SHA256，8 个任务/模型配置×2个平台。此次改变输入与输出应用，不重新导出或重新量化模型。
- 新应用使用 `-march=armv8-a` 分别链接两平台私有 EazyAI/postprocess；完成 AArch64 交叉编译。原模型工程、SDK与旧 dist/archive 不改。
- 主机 ASan/UBSan：1080p↔416 letterbox/分割 mask 逆映射、NV12 框和人脸块化、从处理后亮度生成 ME、pitch 填充、源 PTS 跳帧与倒退拒绝。
- 同一份 GStreamer Reader 和主程序的 host decode-only 版本：H264 MP4（含 B 帧、含空格文件名）解出6帧NV12，PTS 0/100/200/300/400/500ms，字节数正确；已有输出文件拒绝覆盖。
- 用户录屏 `球场投影/97bceaac8ace5b16b15d20b4e81d4609.mp4`：主机读取前3帧，输出1920×1080 NV12，running-time PTS 为0/33333333/66666666ns。本次没有对录屏进行目标板推理或球场标定。
- 依赖闭包、每包 SHA256SUMS、归档与成员校验由打包脚本完成，结果见 manifest。

主机 GStreamer 依赖只下载并解压到 `/tmp/ext_efm_host_deps_20261117`，未安装系统包，未修改 lowlight 或 amba-cvtools310。主机插件扫描出现可选 camera/shout/visual 插件依赖缺失提示；本次使用的 MP4 解码链已成功，完整 stderr 保留在日志。主机解码使用软件解码，不能用于估算板端速度。

输出颜色契约固定为8位SDR、BT.709 limited、MPEG2 chroma siting、逐行、方形像素的NV12；已有编码器的VUI须与之匹配。模型输入通过CPU `GstVideoConverter` 显式转换为full-range RGB，并使用linear、2 taps缩放到letterbox内容尺寸，随后填充与归一化。本版本未用SDK默认VP颜色矩阵处理外部源；SDK源码的默认矩阵与视频range/matrix并非同一契约。黑/白/红及连续帧变化已做主机回归；目标精度与CPU吞吐仍待板测。HDR/隔行源不在本版验收范围。人脸输出明确为`cx,cy,w,h,score`，姿态为`xyxy,score,class,17×(x,y,conf)`，不得共用一种框解释。

## 板端验证顺序

1. 确认本次实际连接方式、固件/SDK版本、CPU、glibc，以及正在运行的摄像头/编码资源。核对 `runtime_compatibility.json`。底层NNctrl/VPROC/Cavalry、`libiav_efm.so.1`、GStreamer及其插件从本板提供。CV75 EFM使用当前SDK DSPv6接口，实际固件ABI待核对。
2. `./run.sh check` 确认动态加载与基础插件；再 `--mode decode --frames 30 --save-nv12` 验证实际 MP4/RTSP codec、PTS、输出颜色和pitch。
3. 同一源 `--mode infer`：保存绘制后的NV12与JSONL，在主机对比相同解码像素的参考推理。检查颜色、归一化、letterbox与输出tensor的dtype/shape/pitch。FP16输出不表示整网FP16或精度无损。
4. 使用现场已配置好的空闲EFM编码流，核对真实stream与RTSP服务映射；`--mode efm --stream N`，VLC读取真实URL。检查编码PTS、首帧、EOS、SIGINT与H264/H265 ME输出。入口不会自动启动或重配资源。
5. 实际RTSP断流测试。本版断流/PTS倒退停止，需重新启动新session，不跨断流拼接时间轴。
6. 完成每种任务精度、吞吐、时延、长稳后再做多进程/多模型混跑。单进程串行处理一模型一输出流；不宣称多路已验证。

本版未验证：目标模型 raw/新输入同像素精度、板端GStreamer解码、RTSP真实输入、EFM喂帧、硬件编码/RTSP输出、各任务显示、道路测速、球场投影、多路和长稳。它们不能由主机通过替代。

## 当前边界

- 注册的 det 权重只输出检测结果；旧包名称里的 `det_track` 不能据此宣称本入口保留跟踪ID。
- YOLO-World需要图像+文本特征双输入；车辆测速需要MOT+标定+源PTS；球场投影需要场地标定。这些业务适配器明确列为pending，未通过默认检测契约冒用。
- `--output-url`只记录实际已有服务URL；入口不创建RTSP服务器，不假定stream0等于/stream1，也不修改原生4K/8K main。
- 文件按PTS实时节奏播放，处理慢于源帧率时可能慢播；RTSP丢旧帧且保留源时间间隔。固定EFM编码帧率与输入VFR/低帧率的关系、网络总时延须实板测量。
- 深度是每帧2%/98%分位映射的相对深度灰度图，不是米；人脸打码仅处理检出的框，不提供漏检隐私保证。

回退：结束本工具进程，切回已有独立包；没有重配需要恢复的系统资源。若用户另行手动重配过EFM/Lua，按该次操作前保存的实际配置恢复。

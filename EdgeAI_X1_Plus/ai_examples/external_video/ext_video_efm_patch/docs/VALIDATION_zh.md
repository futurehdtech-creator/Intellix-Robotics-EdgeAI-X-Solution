# v1.10 本机验证与现场复测边界 / 2026-11-25

## 证据与结论

旧 v1.7 output.zip 的 CPU NV12 已损坏、v1.8 修正旧输入策略，是此前确认的事实；v1.9 用户反馈则是马赛克明显减少、仍偶发，且截图中的 RTP 序号、AU 结构、解码损坏计数均为 0，没有提供同批 raw/完整日志。本轮没有板子连接，不把旧证据直接当成现场剩余缺陷根因。

v1.10 针对一个已在本机复现的盲区：**整条已编码参考帧在 RTP 打包前被上游丢掉（或中继重排/重编号），RTP 序号仍然连续**。v1.9 的序号守卫看不到这种情况，解码器会继续输出花屏，视觉上“流畅但马赛克”。v1.10 在 depay 输出、解码器之前解析 SPS/PPS 和 AU 首条 VCL slice 的 `frame_num`，参考图像链断开时拒绝依赖 AU，直到干净 IDR。该实验证明的是这一类损坏可被拦截，不等于证明现场剩余马赛克的根因就是它。

## 验证结果

| 实验 | 内容 | 结果与边界 |
|---|---|---|
| 整条参考帧丢弃+序号连续 | 真实 x264 Baseline 640x360/30，RTP/TCP loopback；约第40帧丢弃一条参考P帧的全部 RTP 包，并把后续序号改写连续；每版240输出帧 | v1.9：46帧与干净参考不一致，`h264_rtp_missing=0`、`h264_au_dropped=0`；v1.10：0帧不一致，`h264_ref_missing=1`、`h264_au_dropped=46`，PTS严格递增。完整记录 `rtsp_refchain.json` |
| High/B 干净对照 | 同一链路，x264 High、B帧、GOP60，无丢弃 | v1.10 `h264_ref_checked=158`、`h264_ref_missing=0`、0帧不一致；非参考B不会造成误报 |
| 参数集/slice 解析 | 真实 x264 SPS/PPS、AVC codec_data、真实 slice 头；合成 frame_num 序列；B帧、非首slice、隔行、gaps_allowed、未知参数集 | SPS/PPS/AVC-config 解析通过；真实码流 frame_num 与 `trace_headers` 顺序一致；参考链缺口 fail-closed；不可证明的流标记 unchecked 并保持原行为，不冻结 |
| 原RTSP四组 | 真实H264含B帧、loopback TCP，正常接入/丢6包/交付延迟800ms/80ms慢消费者 | v1.10 复跑，输出逐帧SHA匹配干净文件解码，PTS递增；v1.7对照仍复现持续损坏 |
| 晚发重复丢包 | Baseline无B帧及High含B帧；运行后在RTP序号计数300/450/600各丢6包 | v1.10 全部输出匹配干净参考；独立序号计数记录18，GstRTPPacketLost仍为0；帧号链检查未引入误报 |
| 旧策略单设置消融 | v1.7只修改drop-on-latency=true→false | 保留 v1.8/v1.9 对照，不用于宣称解决现场剩余问题 |
| 标记缺失的守卫测试 | 不提供丢包事件、不设CORRUPTED；真实Gst pad callback接AVC caps和RTP序号断档 | 缺口后P帧拒绝，后续IDR恢复；损坏IDR、跨RTP timestamp延迟输出、回绕/重复/迟到/SSRC、AVC/AnnexB长度边界通过 |
| CPU与采集 | MP4含B帧；serial/parallel、prefetch0/1、RGB/RGBx、双份NV12/seq/PTS | 无模型的采集前后逐字节一致；文件覆写拒绝，诊断脚本参数/容量范围/已有目录拒绝及开关转发通过 |
| 原模型/渲染契约 | 16个CV72/75 profile、颜色/letterbox/U8/F16/F32输入、五类任务渲染 | 原模型SHA/ARCH8/9不变；模拟结果同帧绘制及旧输入契约保持；不等于本版真实NN精度板测 |
| EFM字节核对 | 192组cached/mapped、pitch/1080→1088扩展、H264/H265、独立标量oracle | CPU Y/UV/ME逐字节一致；分别篡改Y/UV/ME1/ME0能拒绝；真实EfmSink经mock执行回读/feed，skip_cache_sync仍0 |
| 并发/ISA | ASan/UBSan、队列/prefetch/新守卫TSan；QEMU cortex-a53执行ARM64 NEON；两芯片独立ARMv8-A严格编译 | 通过；QEMU不用于证明板端FPS |

对应机器记录在 `validation/`（部署/源码归档内）或源工程 `build/validation/`：host_tests、regression、worker_sanitizers、neon_emulation、rtsp_integration、rtsp_guard_stress、rtsp_ablation、rtsp_refchain、performance、performance_tools、build_cv72、build_cv75。封包再校验各报告源码哈希，拒绝旧结果套新源。

RTSP测试只监听127.0.0.1，不连接用户LAN/板子，使用本机FFmpeg和临时Linux MediaMTX。参考链检查只读取每个AU的SPS/PPS/首条slice头部（小缓冲，不使用整帧 map），不解析熵编码载荷；不是完整 H.264 校验器。

## 现场复测与定位

1. 原有RTSP/EFM资源保持，停止旧AI写入者，解压本芯片v1.10并指定原v1 BASE。首次正常运行关闭额外采集/回读，记录版本、策略、`H264_GUARD ... ref_chain=frame_num`、health、PERF、播放画面。
2. 若出现马赛克，先看 `h264_ref_missing`：
   - 增加：说明上游编码参考帧在到达板端前丢失/重排；v1.10 应表现为短停/跳帧到干净IDR，而不是持续花屏。检查发布端 ffmpeg/MediaMTX/中继是否在带宽或延迟压力下丢整帧/AU。
   - 不增加且 `h264_rtp_missing=0`：接收到的码流在序号和参考链上连续，问题不在 v1.10 能看到的压缩域范围。必须做同一时段证据：`--save-decoded-nv12`、`--save-nv12`、`--efm-verify-copy 1`，并在PC侧用TCP录制同一时段输出流。decoded 已花查源端/接收/解码；decoded 正常、processed 异常查CPU预处理/绘制/帧持有；两份正常、回读通过但输出录像仍花查DSP/固件/硬编码器/输出RTSP；录像正常而现场VLC花查网络/播放端。
3. 待实际出现异常时做短诊断：保存 decoded.nv12、decoded_frames.jsonl、processed.nv12、frames.jsonl、run.log及同期结果流。60帧双份1080p NV12约373MB；写文件和回读会影响FPS，不与正常运行测速混比。
4. 按seq/PTS对应，依次判断解码后、绘制后、EFM CPU映射和编码播放。没有采到异常不能证明关闭；EFM回读通过只说明CPU映射检查当时一致，不能排除DSP缓存、固件/编码、另一生产者或输出传输。
5. 需要两芯片实际NN/颜色/精度/EFM显示/输出TCP/退出/长稳证据；本次不改变码率、GOP、资源Lua、OVERLAY、底层库或系统环境。

已知限制：新参考链守卫仅H264 AU，且只覆盖参考图像 frame_num 连续性；非参考B丢失不处理（不影响参考链）；缺口在下一条参考AU处确认，若两者之间还有非参考B，可能已放行极短窗口（本机x264 Baseline/High为0帧），带 `gaps_in_frame_num_allowed_flag=1`、隔行/场编码或无法解析参数集的流不检查。RTP buffer-list仍明确报错。完整H264 slice/熵编码、源端已编码损坏、未标记解码隐蔽错误、EFM DSP可见性均需实际采集确认。源端须周期IDR，等待恢复可能暂停画面；30秒没有可用帧会报错退出。

## 依据

GStreamer gst-libav 1.22 `output-corrupt` 只控制 libav 已标记损坏帧的输出，不能把“没有标记”当作像素完整性的证明。H.264 frame_num 语义见 ITU-T H.264 7.4.3/8.2.1；本机使用 x264 High/B 流的 `trace_headers` 逐帧核对参考图像 frame_num 递增顺序。EFM feed 的缓存同步与frame索引沿用本地Cooper2.5.4 SDK实现，没有修改SDK。

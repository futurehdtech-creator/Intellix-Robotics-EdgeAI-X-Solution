# 验证记录与CV75板端验收表

当前：CV75板端未连接，以下硬件项均为待测试，不能以模型文件存在作为成功依据。

| 验证层 | 当前结果 | 板端需保存的证据 |
|---|---|---|
| 四个补编模型的CV75 parser/VAS/cavalry_gen | 编译成功 | build_reference/logs与model/cavalry_info.txt |
| 原CV75 Det-S/Det-N/Pose-N/Depth模型 | 复用原始bin，记录哈希 | 各model manifest |
| ARMv8-A应用和seg/depth后处理 | 本机交叉编译成功 | build_apps.log与ELF依赖/指令扫描 |
| 子包完整性/独立依赖/脚本 | 由服务器verify_suite.py检查 | HOST_VERIFICATION.json |
| CV75 raw推理 | 待实板验证 | nnctrl版本、模型加载日志、输出tensor |
| CV75单路1080p摄像头/OSD | 待实板验证 | probe、推理日志、1080p RTSP截图与视频参数 |
| CV75双路1080p混跑 | 待实板验证 | 两路FPS、无串框、内存/VP/DDR、温度 |
| CV75单/双路打码EFM | 待实板验证 | manual_feed、同帧打码、无旁路、EFM吞吐 |
| 精度/长稳 | 待实板验证 | 同输入主机对比，至少持续运行记录 |

建议依次：det-n→det-s→pose-n→pose-s→seg→depth→face-v8→face-s，然后双det、det+seg及其他组合。

每个案例记录：设备compatible、CPU features、SDK/内核、glibc、NNctrl/VPROC版本、模型哈希、输入canvas、输出stream、每路1920×1080、编码FPS/码率、实际AI FPS、平均/P95推理wall time、CPU/DDR/VP、峰值内存、持续时间、异常与重试。

双路成功标准：两路输入独立、OSD区域独立、可连续播放两个1080p流；任一路异常不能让另一条残留占用；明确记录两路模型争抢VP后的实际速率。分辨率为1080p@30资源配置不等于模型推理也有30FPS。

人脸包需额外验证场景漏检：背光/遮挡/小脸/快速运动；模型无结果时不等于画面中没有脸。打码只减少可见细节，不应声明不可逆匿名化或零隐私风险。

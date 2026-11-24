# CV75 validation and acceptance checklist

中文：[VALIDATION_zh.md](VALIDATION_zh.md).

**Target-board execution has not been performed for this suite.** Compilation,
host checks and the presence of a .bin do not prove successful deployment.

| Layer | Status / required evidence |
|---|---|
| Target model compilation | Target-specific compiled models and provenance retained; inspect model/cavalry_info.txt and build_reference logs/config |
| ARM applications/runtime | Cross-compiled baseline; host ELF dependency, symbol and ISA checks |
| Package checks | Hashes, launcher mock tests and resource checks; see HOST_VERIFICATION.json |
| Raw NPU inference | Pending board model-load logs, NNctrl/Cavalry versions, output tensors and timings |
| Single live AI | Pending 1080p canvas mapping, preprocessing, OSD/EFM alignment and continuous RTSP playback |
| Dual live AI | Pending independent results/OSD, both measured AI rates, encoding rates, VP/DDR contention and partner cleanup |
| Face EFM | Pending ABI, manual-feed setup, same-frame masking, throughput, error handling and missed-face evaluation |
| Accuracy/endurance | Pending same-input host/board comparisons, sustained run, temperature, memory and exceptions |

Suggested order: Det-N, Det-S, Pose-N, Pose-S, Seg, Depth, Face-V8, Face-S;
then dual detection, detection+segmentation and the remaining combinations.
CV7 additionally includes Nano-Seg; its FP32 host export check does not certify
NPU quantization accuracy. The old CV7 Det-S raw/no-OSD result is historical
baseline evidence only, not validation of all new models in this suite.

Record device-tree compatible, CPU features, glibc, kernel/SDK, NNctrl/VPROC,
model SHA256, canvas/encoder/RTSP mapping, resolution, encoder FPS/bitrate,
measured AI FPS, mean/P95 inference wall time, CPU/VP/DDR load, peak memory,
temperature, duration, exceptions and recovery behavior. Video configuration
at 30 fps is not a promise of 30 inference FPS.

CV7 must preserve the untouched 7680x4320 original and confine AI to 1920x1080
branches. CV7 dual cases are same-camera dual algorithms; CV75 dual cases use
two independent 1080p camera inputs. Neither implies batch=2 or cross-camera ReID.

Face detection misses can expose faces; the intentionally retained CV7 original
is unmasked. Do not describe this system as irreversible or risk-free anonymization.

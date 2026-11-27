# Validation record, 2026-11-17–18; sealed 2026-11-18

Scope: CV72 ARCH8 / CV75 ARCH9. No board connection or resource reconfiguration in this session.

Passed: all 16 model hashes against genuine existing target artifacts; ARMv8-A cross-builds; host ASan/UBSan tests of inverse letterbox/masks, NV12 drawing/mosaic, padded ME generation and PTS gaps/discontinuities; shared Reader/main decode-only host execution of a six-frame H264/B-frame MP4 including a filename with spaces; exact PTS intervals and NV12 byte count; overwrite guard. The user's screen recording was also decoded for three frames at 1920×1080, with PTS 0/33333333/66666666 ns. No target inference or field projection was run on it. Package scripts audit dependency closure, file checksums and archive members.

Host GStreamer dependencies were downloaded and extracted under /tmp only. No system packages or lowlight/amba-cvtools310 environment were changed. Optional unrelated plugin loading warnings are preserved in the user-clip log; MP4 decoding completed. These host tests used software decoding and establish no target throughput.

Required board sequence:

1. Confirm current connectivity, CPU/firmware/glibc and actual Lua/encoder resources. Compare runtime_compatibility.json. Match board EFM, GStreamer and driver libraries. CV75 DSPv6 EFM ABI remains pending.
2. Run check, then decode-only with the actual file and RTSP codec. Inspect NV12 color, dimensions, PTS and decoded stride handling.
3. Run inference without EFM and save a short processed NV12/JSONL sequence. Compare identical decoded pixels with the source reference, including color, normalization, letterbox, tensor dtype/shape/pitch and task accuracy. FP16 output does not establish full-network FP16 or lossless precision.
4. Attach a confirmed spare running EFM encoder, verify actual stream-to-RTSP mapping, and inspect VLC output. Check first frame, EOS, stop behavior, encoding timestamps and H264/H265 ME. The tool never configures those resources automatically.
5. Test RTSP loss and restart. This release stops on error/backward PTS and starts a new timeline on a new session.
6. Validate each task's accuracy, throughput, latency and soak stability before multiple processes/models. Multi-stream operation remains untested.

Pending: target raw/new-input reference comparison, board MP4/RTSP decode, EFM feeding, hardware encoding/RTSP output, all task display/accuracy, calibrated speed, field projection, multi-stream and soak tests. Host/local success cannot replace these layers.

Additional limits: detection is not tracking; YOLO-World requires its text-feature input adapter; speed requires tracking and measured calibration; relative depth is not metric; detected-face mosaic does not guarantee every face is detected. --output-url only records the existing service URL. VFR/slow-input behavior with a fixed-rate EFM encoder needs hardware testing.

Rollback: stop the new worker and return to the existing independent application. No native files or system resources were changed by this tool. Any separately authorized manual resource changes need their own saved configuration for restoration.

The explicit decoded output contract is 8-bit SDR NV12, BT.709 limited, MPEG2 chroma siting, progressive, square pixels. Match the existing encoder VUI to it. CPU GstVideoConverter produces full-range model RGB using linear, two-tap resizing; this avoids the different default SDK VPROC range/matrix. Black/white/red and changing-frame checks passed on the host; target accuracy and CPU throughput remain pending. HDR/interlaced input is outside this release validation. Face rows are cx,cy,w,h,score before NMS; pose rows are xyxy,score,class,17×(x,y,conf).

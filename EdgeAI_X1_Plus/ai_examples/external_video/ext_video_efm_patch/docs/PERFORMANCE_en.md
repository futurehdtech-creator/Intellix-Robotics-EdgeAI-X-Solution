# v1.10 performance check / 2026-11-25

Normal defaults retain parallel/queue1/ahead0/RGB/row/mapped/TCP500ms. No new pacing, model calls, full-frame hashing, redecoding or per-packet logging was added. Decoded/raw capture and EFM readback are opt-in; disabled capture does not perform its per-frame timer/write.

The new check reads RTP headers as before, then only the SPS/PPS and first VCL slice heads of each AU (at most a 1KB NAL-head copy, usually tens of bytes), skipping encoded picture payload and never mapping the whole compressed frame. frame_num parsing uses small fixed buffers and no entropy decoding. 17000 parity cases pass and a 512KiB AVC payload remains split into 8 memory blocks. AnnexB still scans start codes; the AVC performance result does not cover every negotiated format.

Paired host test: real RTP→rtph264depay→avdec_h264→fakesink, unpaced 1080p Baseline, 240 frames/5212 packets per run, same allowed CPU, alternating order, one warmup per version and 8 measured rounds. Median CPU/frame: v1.8=2.137102ms, v1.10=2.158677ms (+1.0095%); median wall/frame: 2.137729→2.159238ms (+1.0061%). All 240 pictures output per run. Host gates ≤3% CPU/≤5% wall regression pass. Raw results: validation/performance.json.

This is an x86 receive/decode overhead check, excluding network waits, preprocessing, NN and EFM/encoding. It is neither a target FPS prediction nor a promise of zero overhead. Actual CV72/CV75 full-pipeline no-regression remains unverified.

Opt-in board runner:
`sh tools/compare_board_speed.sh V18_DIR V110_DIR BASE SOURCE EFM_STREAM NEW_OUT_ROOT [600]`

After stopping other AI writers, it executes three paired normal EFM runs with identical flags and no diagnostics, reverses the middle pair, and retains logs/metadata. It attaches existing resources without starting/restarting video or RTSP and never kills other processes. Use matching chip packages, persistent source and comparable load/thermal conditions. MODEL_ID optionally selects another registered model.

Copy results to the server and run `python3 tools/compare_board_speed.py RESULTS`. It reports median pipeline FPS and per-run stage metrics with a 3% default tolerance; rejects incomplete/version-mismatched/diagnostic runs. The operator must ensure source/model/resource/load equality. A local MP4 is more repeatable but does not exercise the new RTSP guard; RTSP is needed to cover that path.

Recovery pauses caused by actual upstream reference loss are not normal-processing throughput. Count recovery duration and frequency separately; emitting damaged pictures to keep an FPS number is not an acceptable performance target.

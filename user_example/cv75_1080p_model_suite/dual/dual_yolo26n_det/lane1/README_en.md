# lane1: CV75 deployment guide

中文：[README_zh.md](README_zh.md). English documentation update: 2026-11-03.

## Model and task

### YOLO26n lightweight detection and person tracking

The model detects 80 COCO categories. SDK-MOT/ByteTrack tracks
`person` (class 0) by default; this is not a person-only trained detector.
The wrapper uses RGB VP preprocessing with letterbox enabled by default.
`CONF_THRESHOLD=0.25`, `TOP_K=200`, `TRACK_CLASS_ID=0`, and `LETTERBOX=1`
are the default detection settings. `DISPLAY=0` disables OSD for inference-only
live testing. `MAX_FRAMES=0` means no frame-count limit for this application.

```sh
# Optional image-input smoke test (detection packages only).
./run.sh file ./test_images/bus.jpg /tmp/detection_file_test
# Optional live inference without OSD; video must already be initialized.
DISPLAY=0 ./run.sh live
```

## Video routing

Video input/output is 1920x1080 per camera. Resource templates target 30 fps.

| Output | Canvas | Encoder stream ID (zero-based) | Typical RTSP path | Resolution |
|---|---:|---:|---|---|
| Camera / lane 0 | 0 | 0 | /stream1 | 1920x1080 |

Dual cases use TWO independently captured cameras/canvases, without stitching.
Initialize the actual CV75 sensor, bridge and AAA using board-vendor scripts;
the templates do not provide universal sensor initialization.

## Board commands

Copy/extract this entire standalone folder to the matching board. The following
commands run from this package root; Linux AArch64 is required.

```sh
# Check transferred files; this does not prove runtime/hardware compatibility.
./run.sh check
# Inspect the selected target/model metadata.
./run.sh info
# Test model loading/inference with the bundled input, without a camera.
./run.sh raw
# Initialize the camera/video chain using the board's working startup script.
# Then inspect the existing canvas/encoder mapping.
./run.sh probe
# Start live processing; Ctrl+C stops this run.
CANVAS_ID=0 STREAM_ID=0 DISPLAY=1 ./run.sh live
```

This lane-local README describes its standalone model defaults. Within a
dual case, run `../run_dual.sh live` from the parent package instead; the parent
sets the correct lane-specific mapping. Do not take over video from a lane.

Open the following URLs in VLC on a client (replace BOARD_IP; actual
RTSP port/path mapping depends on the board server):

```text
rtsp://BOARD_IP/stream1
```

## Video setup: attach first, takeover only when needed

`live` attaches to existing PREVIEW/ENCODING resources by default. Check
`resources/video.lua` and use the board's working camera startup first.
If resources differ, stop ALL existing AI/OSD/EFM clients and review the sensor,
VIN, canvas and stream configuration before opting into the following command:

```sh
# WARNING: interrupts current encoding/preview and reconfigures video resources.
# Run from THIS package root, after reviewing resources/video.lua.
sudo ./prepare_video.sh --takeover
```

The CV75 script reuses an already initialized sensor; it does not change GPIOs
or load sensor modules. `BITRATE=6000000` is the template bitrate (bits/s).
If the actual sensor only supports a native 4K mode, keep that valid VIN mode
and adapt the downstream 1080p windows rather than forcing an unsupported mode.

## Compatibility and validation status

Models are compiled for CV75 with `cv75.env`; the tool's header alias
`cv7s` is not CV7 ARCH12. CV72/CV7 model binaries are not substitutes.
Applications/ARM postprocessing use an ARMv8-A baseline (Cortex-A73-compatible).
The private GCC14 libstdc++ requires **glibc >= 2.38**. Do not replace the board's
libc or loader; rebuild against the correct target sysroot for older systems.
EazyAI core is 0.6.7 with compatible baseline utils 0.6.5. The target board must
provide its own `libnnctrl.so.3`, `libvproc.so.3`, and `libcavalry_mem.so.0`.
Never overwrite these driver-facing libraries with another chip's versions.

The available SDK output was cv72_gage. EFM helpers use the same-version DSPv6
IAV ABI, but compatibility with the target board is **not yet established**.
Rebuild against matching target headers/libraries when required.

Model compilation and host checks have been completed; this release does NOT
claim completed target-board inference, OSD/EFM, accuracy, FPS or endurance tests.
30 fps is a video-resource configuration target, not a measured AI rate.
See `manifest.json`, model metadata and validation records for provenance.

## Stop, logs and troubleshooting

- Ctrl+C stops this run's model process(es), not the board camera/RTSP service.
  Use the board's existing RTSP server; the package does not start another one.
- `check` verifies hashes only. `raw` uses the bundled calibration tensor and
  does not test camera decoding, live preprocessing, postprocessing or OSD.
  It writes raw tensor test outputs; this is not a recording of live video.
- `probe` queries existing IAV canvases/streams; initialize video first.
  An IAV-state error means PREVIEW/ENCODING was not ready or was lost.
- VDG/NNctrl architecture errors require the correct target model/tool/runtime,
  not renaming a binary. `Illegal instruction` requires checking CPU ISA and
  every loaded runtime library. Missing .so errors require dependency checks.
- OSD allocation failures require the correct 1080p stream and overlay resource
  setup. Do not draw on the CV7 8K original or use VOUT as an unverified fallback.
- Ordinary dual logs are `/tmp/cv75_CASE/lane0.log` and `lane1.log` by
  default (`LOG_DIR` overrides the directory). Single results use
  `/tmp/cv75_MODEL_cCANVAS` (`OUTPUT_DIR` overrides it). Face EFM diagnostics
  are printed to the invoking terminal; redirect only when needed.
- Live scripts do not automatically record video. Temporary outputs/logs may
  still grow: manage `/tmp`, persistent storage and log retention for long runs.
- After a dual failure, confirm old processes have exited before removing a
  stale `running.lock`. Do not run competing OSD/EFM clients on the same stream.
- Measure AI inference rate separately from encoder/RTSP FPS; shared VP/DDR
  and CPU resources can limit mixed-model throughput. No dual 30-AI-FPS guarantee.

See [license/provenance notes](LICENSE_NOTES_en.md); retain all original notices.

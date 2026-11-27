# test_multi_ai_process

Comprehensive test program for **multi-input inference** and **detection result output**. It runs multiple video sources (URI, local file) in parallel, each with its own GStreamer pipeline and optional NN model, and outputs detection results via callback and optionally to JSON file, log file, or TCP network.

## Overview

- **Multi-input**: Combine `--uri1`, `--uri2`, and/or `--file1` (at least one required). Each source runs in a separate pipeline and thread.
- **Per-source model**: Use `--model` for all sources, or `--model2` (and `--label2`) for the second source.
- **Output**: In addition to in-process callback statistics, results can be written to:
  - **JSON file** (NDJSON, one line per frame): `--json-file PATH`
  - **Log file** (human-readable, with bbox details): `--log-file PATH`
  - **TCP** (one JSON line per frame): `--network HOST:PORT`

Stop with **Ctrl+C**; the program prints a per-source summary (frame count, detection count, class breakdown).

## Build

From the `unit_test` directory:

- **With amba.mk**: Build the package that includes this test; the binary is `test-multi-ai-process`.
- **With unit_test Makefile**: `make` (or build the `test-multi-ai-process` target). The executable is generated as `test-multi-ai-process`.

Dependencies: libamba-gst-helper, GStreamer, GLib, and (for NN) nnstreamer/amba_cvflow as used by the helper.

## Command-line options

| Option | Short | Description |
|--------|--------|-------------|
| `--uri1` | `-u` | First source URI (e.g. `rtsp://host:554/stream` or `file:///path/to/video.mp4`). |
| `--uri2` | | Second source URI (optional). |
| `--file1` | `-f` | First (or additional) source as local file path; uses demux (e.g. qtdemux/h264parse/avdec_h264). |
| `--model` | `-m` | NN model path; used for all sources if `--model2` is not set. |
| `--model2` | | Model path for the second source (optional). |
| `--label` | `-l` | Label file path. |
| `--label2` | | Label file for the second source (optional). |
| `--scaled-size` | `-s` | Scaled size `W:H` (default `416:416`). |
| `--tensor-filter-custom` | `-T` | tensor_filter custom string (default: `in_name:images,out_name:output`). |
| `--postp-type` | `-P` | Post-processing type (default: `amba_yolov5`). |
| `--json-file` | | Append one JSON line per frame to file (NDJSON). |
| `--log-file` | | Write human-readable log to file (with bbox details). |
| `--network` | `-n` | Send JSON to `HOST:PORT` over TCP. |

GStreamer standard options (e.g. `--gst-debug-*`) are also available.

## Usage examples

**Single URI, one model, log to file:**

```bash
./test-multi-ai-process -u rtsp://192.168.1.100:554/stream \
    -m /path/to/model.bin -T "in_name:images,out_name:output" -P amba_yolov5 \
    --log-file /tmp/det.log
```

**Two URIs (e.g. RTSP + file), one model:**

```bash
./test-multi-ai-process -u rtsp://192.168.1.100:554/stream -n file:///path/to/video.mp4 \
    -m /path/to/model.bin -T "in_name:images,out_name:output" -P amba_yolov5 \
    --log-file /tmp/det.log
```

**URI + local file (demux), two models, JSON output:**

```bash
./test-multi-ai-process -u file:///path/to/video.mp4 -f /path/to/other.mp4 \
    -m /path/to/model.bin -m2 /path/to/model2.bin \
    -T "in_name:images,out_name:output" -P amba_yolov5 --json-file /tmp/det.json
```

**Single URI, send detection JSON to TCP server:**

```bash
./test-multi-ai-process -u rtsp://host/stream -m /path/to/model.bin \
    -T "in_name:images,out_name:output" -P amba_yolov5 --network 127.0.0.1:9000
```

**Custom scale and label:**

```bash
./test-multi-ai-process -u file:///video.mp4 -f /other.mp4 \
    -m /model.bin -l /labels.txt -s 640:640 \
    -T "in_name:images,out_name:output" -P amba_yolov5
```

## Output

- **Console**: At the end (or after Ctrl+C), a summary is printed per source (source index, frame count, detection count, and per-class counts).
- **JSON file** (`--json-file`): Each line is a JSON object with `source_id`, `frame_id`, `valid_det_count`, and `detections` (array of bbox with `class_id`, `x`, `y`, `width`, `height`, `prob`).
- **Log file** (`--log-file`): One line per frame with source_id, frame_id, count, and optional bbox details.
- **Network** (`--network`): Same JSON as one line per frame, sent over TCP to the given host and port.

## Stopping

Press **Ctrl+C** (or send SIGINT/SIGTERM) to quit. The program will stop all pipelines and then print the summary.

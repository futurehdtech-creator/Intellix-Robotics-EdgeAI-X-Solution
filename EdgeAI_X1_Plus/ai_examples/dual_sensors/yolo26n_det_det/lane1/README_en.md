# yolo26n_det_track_416: CV75 Single-Channel 1080p Deployment Package

This package contains the CV75 model, AArch64 program, private runtime, calibration samples, resource template, and verification files; it does not reference projects outside the package. Video input and output are both 1920×1080@30, while the model input is 416×416; the model itself has not been changed to 1080p.

Status: compiled and statically checked on the host; **not yet validated on a physical CV75 board**. Actual AI frame rate and accuracy are not guaranteed. Cooper DSPv6-compatible NNctrl/VPROC/IAV and glibc 2.38 or later are required. This package cannot be used on CV7 ARCH12/CV72. Do not overwrite the system libc or driver runtime libraries.

## Run on the Board

```sh
./run.sh check
./run.sh raw /tmp/yolo26n_det_track_416_raw
# First use the board's existing script to start the 1080p camera and confirm that IAV is in PREVIEW/ENCODING state
./run.sh probe
CANVAS_ID=0 STREAM_ID=0 DISPLAY=1 ./run.sh live
```

stream0 is normally available at `rtsp://BOARD_IP/stream1`; refer to the board-side `rtsp_server` mapping for the actual URL. Ctrl+C stops the application but does not stop the existing camera or encoding service. Before testing, do not run another example that uses the same stream, OSD, or EFM resources.

## Video Resources

By default, the package only attaches to existing resources; it does not switch sensors, modify GPIO, or stop other processes. If the board's existing 1080p resources are suitable, takeover is unnecessary.
To use this package's configuration, first stop existing AI/EFM applications and confirm that vsrc0 and the 1080p mode in `resources/video.lua` match the actual sensor, then explicitly run:

```sh
sudo ./prepare_video.sh --takeover
./run.sh live
```

This command stops the existing encoding and preview processes. It does not load sensor/bridge drivers or start AAA; initialize those devices first with the CV75 board vendor's scripts. The resource template still requires validation on the target board. If preview fails, the script exits immediately without continuing to query the canvas.

The OSD package reserves a 64 MiB overlay with a single-channel offset of 0. It supports only this set of 1080p templates and cannot be used directly for 8K. Low-latency video encoding and AI frequency are different metrics.

## Output and Acceptance

Inference output and logs are written to `/tmp` by default; local video is not saved. Validate the model architecture in raw mode first, then verify one-to-one canvas/stream mapping, bounding-box positions, actual frame rate, CPU/DDR usage, and long-term stability. See the top-level `LICENSE_NOTES.md` for SDK and model license terms.

This package performs 80-class detection together with person tracking through SDK MOT/ByteTrack. `TRACK_CLASS_ID=0` selects the person class; set `DISPLAY=0` for inference without display. Use `./run.sh file ./test_images/bus.jpg /tmp/file_test` for a file-based test.
